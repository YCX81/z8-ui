# Direct OpenVG backend for menu pages

**English** · [简体中文](ui-backend.zh-CN.md) · [Issue #11](https://github.com/YCX81/z8-extended/issues/11#issuecomment-8178571006) · [Host API](https://github.com/YCX81/z8-extended/blob/feat/ui-framework/core/ui/z8_present_native.h) · [VG profile](../sdk/z8_backend.h)

Start with one Extensions row. Keep focus, scrolling, input and settings in the stock controller. The owner updates the toolkit outside the GUI lock. The native paint callback gives the Draw Unit direct access to the current OpenVG target. This path skips `ZpFrame` composition and `FxScene` translation.

## Try it

Run `bash tools/check_backend.sh` with Clang. It builds [a minimal backend](../examples/marker.c) against the public SDK and exercises the VG calls and refresh timing. In z8-extended, run `bash tests/ui/paint.sh` to test the same backend through the native adapter under ASan and UBSan. [Integration instructions](https://github.com/YCX81/z8-extended/blob/feat/ui-framework/docs/ui-integration.md) cover both checkout modes.

Compile **every translation unit** that shares `ZpNative` or `FxNativeDisplay` with `-DZ8_UI_DIRECT_PAINT=1`, including the display driver and the host. The flag changes struct sizes. Rebuild all objects together. Default builds keep the previous layout. With the flag on, an unbound instance still uses the scene path. This is a trusted, statically linked C interface. Card packages remain data only. The standard firmware build does not install a menu hook for this API or include LVGL.

## Owner and painter

| When | Contract |
| --- | --- |
| Open or switch output | Use zeroed, long-lived `ZpNative` and `ZpSession` storage. Call `zp_native_retarget` with a fresh nonzero output epoch, then `zp_open` and `zp_native_set_backend`. Binding requests the first frame. Keep the backend table and context alive through release. |
| `update(ctx, view, now_ms, &next_ms)` | Optional. Runs once on the owner before acquiring the GUI lock. Consume input, advance timers, prepare layout and cache resources. Copy any needed view data. The view expires on return. |
| `paint(ctx, target)` | Required. Runs synchronously inside the native GUI traversal. Only draw the prepared content. Borrow `target` and its VG context for this call. Avoid I/O, waits, GUI calls, recursive submissions and independent workers. |
| Close or bypass | Stop producers. Call `zp_native_release` before `zp_close` and before the native page is destroyed. On `FX_BUSY` keep all storage alive and retry on a later owner turn. A successful retarget releases and closes the old session and requires a new binding. |

Serialize operations on one owner task. The host grants one paint per submission under the GUI mutex. It acquires **GUI → graphics → VG RPC**, finishes once after paint, restores VG state, releases in reverse order and submits outside the GUI lock. Each additional or unsolicited traversal of the painter just requests another frame. Nested present, release, retarget and rebind on that instance return `FX_BUSY` before taking the lock. The guard checks reentry. Task affinity remains the caller's responsibility.

## Timing and invalidation

- `zp_clock_ms()` reads the AArch64 physical counter and its frequency on target, and the monotonic clock on the host. Compute elapsed time with unsigned 32-bit subtraction. The clock wraps after about 49.7 days.
- `next_ms` is relative to the frame's **start**. `UINT32_MAX` is idle, the default. Zero schedules the next millisecond. A 16 ms delay is a deadline suggestion. A shorter stock timeout still wins.
- `zp_native_request(n)` sets an atomic flag. Multiple requests coalesce. Requests made during update or paint survive the current frame. This operation alone does not wake a sleeping task. Cross-task producers must also notify the owner through its event queue and respect the instance lifetime.
- Call `zp_native_due` before `zp_native_present`. Present always forces a frame. After painting, read the clock again and shorten the existing wait with `zp_native_wait`. A result of zero means service the next owner turn without blocking. Adapt that value to the OS wait convention.
- **Request a redraw after stock navigation, focus changes and scrolling.** The stock list can overwrite a row without visiting the attached painter. Use the controller's redraw notification even when animations are idle.

## Minimal marker

Use the measured GUI backing plane for `plane.width` and `plane.height`. The logical view is fitted into `plane.viewport`. The example places an 8 × 8 cyan marker at its top left and converts Y to OpenVG's lower-left origin. Pass `NULL` for `previous` on first use. On an output change, pass the outgoing view while it is still valid. Call `owner_step` outside any stock paint callback.

```c
#include "z8_present_native.h"

/* Link examples/marker.c from z8-ui with the native host. */
extern const ZpBackend zp_marker;
static const ZpPlugin session_type = {.abi = ZP_ABI};

FxResult start_marker(ZpNative *n, ZpSession *s, const ZpView *previous,
                      const ZpView *view, const ZpOutput *plane) {
    FxResult rc = zp_native_retarget(n, s, previous, plane);
    if (rc != FX_OK) return rc;
    if (!zp_open(s, &session_type, view)) return FX_EMPTY;
    rc = zp_native_set_backend(n, &zp_marker, NULL);
    if (rc != FX_OK) zp_close(s);
    return rc;
}

FxResult owner_step(ZpNative *n, ZpSession *s, void *page, const ZpView *view,
                    int stock_redrew, uint32_t *stock_wait_ms) {
    if (stock_redrew) zp_native_request(n);
    uint32_t now = zp_clock_ms();
    if (zp_native_due(n, now)) {
        FxResult rc = zp_native_present(n, page, s, view, now);
        if (rc != FX_OK) return rc;
    }
    *stock_wait_ms = zp_native_wait(n, zp_clock_ms(), *stock_wait_ms);
    return FX_OK;
}
```

The host supplies identity path and image matrices and source-over blending. It clears no pixels on entry. Clip to `target->viewport` yourself. The host restores matrix mode, both matrices, fill binding, clear color, image quality and mode, blend mode, and the masking, color transform and scissoring enables. Restore other state you modify, including stroke settings and scissor rectangles. Use the typed VG functions in `target->vg` and check any optional entries before use. Call `target->vg->create_path()` to create a standard float path. For integer-only AArch64 code the [path helper](https://github.com/YCX81/z8-extended/blob/feat/ui-framework/core/display/native_vg_call.S) handles the floating-point call convention.

Return `FX_OK` for a completed frame. Use `FX_EMPTY` to decline before drawing. A bypass or decline releases the backend. A stale view, lost target, missing callback or drawing error triggers fallback and a detach attempt. A successful detach requests a stock repaint. Keep the stock controller usable and handle `FX_BUSY` before freeing anything. Reopen explicitly after a failed session.

## LVGL 9.6.1 integration trial

For **one active default display**, a host test with a software draw buffer and a synchronous mock flush used this sequence.

1. Set `lv_tick_set_cb(zp_clock_ms)` after initializing LVGL. Configure the display and remove its automatic refresh timer once with `lv_display_delete_refr_timer(d)`.
2. In `update`, run `lv_timer_handler()`, set `*next_ms` from the remaining timer delay and prepare layout. Invalidate the affected LVGL region when stock rendering overwrites it. Requesting a host frame alone leaves a clean LVGL tree unchanged.
3. In `paint`, run `lv_display_refr_timer(NULL)` for the default display. Keep drawing and flush completion synchronous. The refresh path can still perform layout and dispatch events. Check lock duration, allocations and event handlers before enabling any widget.

With the automatic timer present, the control run flushed during the timer handler. After removal, four update passes produced zero flushes and four explicit refreshes produced four. Repeating refresh without a dirty area produced none. The [pinned refresh code](https://github.com/lvgl/lvgl/blob/v9.6.1/src/core/lv_refr.c) also explains why `lv_refr_now(d)` skips that display once its timer is gone.

This test covers scheduling. The LVGL OpenVG Draw Unit, fonts, memory budget and simultaneous active LVGL displays still need separate validation. Switch the active output through the host for the first trial.

## What ran on the emulated Z8

Before the repository split, five C3.11 full-system QEMU 11.1.1 runs switched from LCD to EVF and back. Instrumented test builds used stock GUI dispatch and a direct OpenVG marker.

- All 49 submissions completed. In a separate observation run the stock Extensions page dispatched 65 row callbacks. The sampled updates, paints and row callbacks ran on the same menu task. Updates ran outside the three locks. At stock callback entry only the GUI mutex was held. Inside backend paint all three were held.
- No spontaneous nesting was observed. Three injected recursive object callbacks reached depth two. Backend paint stayed at depth one. Recursive present and release returned `FX_BUSY`.
- A 16 ms request produced intervals of 16–25 ms in nine samples. Four explicit invalidations restored the marker after navigation. The emulated clock and compositor cannot establish hardware frame rate.
- The observed list buffers were 640 × 694 for Extensions and 640 × 2724 for the photo menu. Query actual geometry at attachment. On all three Extensions visits, the sampled list pixels matched the stock image after release.

These observations cover the tested menu paths only. The integration harness supplies the owner wait point and navigation notifications. The public backend provides the scheduling functions and native callback. Hardware behavior and LVGL rendering on the camera remain unverified.
