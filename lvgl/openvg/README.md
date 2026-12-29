# LVGL OpenVG Draw Unit

Start the LVGL **9.6.1** port here. This directory describes the integration point. It currently contains no LVGL distribution or Draw Unit implementation.

1. Build the [marker](../../examples/marker.c) with `bash tools/check_backend.sh` in the repository root. Replace its paint callback in a new backend and keep the same [SDK contract](../../sdk/z8_backend.h).
2. Begin with a single [Extensions row](../../plugins/extensions/z8_extensions.c). Keep the stock controller in charge of focus, input and scrolling. Test the normal, selected and disabled states.
3. Run timers in `update` and submit synchronous OpenVG operations through `target->vg` in `paint`. Only the host manages the target, locks and finish. Check the [refresh experiment](../../docs/ui-backend.md#lvgl-961-integration-trial) before choosing a refresh timer.
4. Measure static storage, peak heap, callback duration and missing glyphs. Check fallback, repaint after navigation and both display routes through the [firmware integration tests](https://github.com/YCX81/z8-extended/blob/feat/ui-framework/docs/ui-integration.md).

Keep camera addresses, firmware hooks and the native driver in the host repository. Submit the portable configuration, allocator, font adapter, drawing code and host tests here. The first exercise targets one active display. Document any additional VG function needed by the adapter in [issue #11](https://github.com/YCX81/z8-extended/issues/11).
