# 背屏与电子取景器

[显示目标](../sdk/z8_output.h) · [原生适配器](https://github.com/YCX81/z8-extended/blob/feat/ui-framework/core/ui/z8_present_native.h) · [对焦框](ui-focus.zh-CN.md) · [测试](../tests/ui/test_output.c)

[双屏路由](../runtime/z8_output.c)可以脱离固件独立编译。插件在逻辑坐标中排版。宿主掌握当前输出、可见区域和画布寿命。显示目标不会修改相机的眼感应、息屏或输出设置。

## 横屏几何

表中区域使用左上角和宽高，右、下边界不包含在内。菜单列来自 C3.11 横屏整机仿真的图形缓冲。取景列沿用 [Layer 0 几何表](https://github.com/YCX81/z8-extended/blob/feat/ui-framework/core/layer0/layer0_provider.c)。不同固件、旋转、放大、其他裁切或外接输出需由宿主重新确认。

| 输出画布 | 菜单最终区域 | 3:2 取景 | 16:9 取景 |
| --- | --- | --- | --- |
| 背屏 1024×682 | 0,0 · 1024×682 | 0,0 · 1024×682 | 0,54 · 1024×576 |
| EVF 1280×960 | 160,160 · 960×640 | 0,54 · 1280×852 | 0,120 · 1280×720 |

用 `zp_output_menu` 取得菜单最终区域，用 `zp_output_live` 取得图像区域。若相机已经提供本次实际区域，优先使用实测值。整个菜单可能先画到 720×480 的共享平面，原厂合成器再把它放到上表位置。此时原生绘制应绑定 720×480 全平面，只在物理触控映射时用最终区域。把最终区域再次套在该平面上会重复缩放。滚动列表的内容高度也不能用作整屏高度。若挂接在列表本身，须先确认具体页面的缓冲尺寸和有效区域，见[原生绘制实测](ui-backend.zh-CN.md)。

## 切换和事件

1. 显示服务为同一条输出路径递增非零 `epoch`。切屏、换画布、改比例都需要新值，输入采集同时记下该值。页的 `generation`、识别帧号与显示代次独立。
2. 使用 `z8-extended` 原生适配器时，在 GUI 所属线程停止旧页提交。保留旧视图，调用 `zp_native_retarget`。它终止手势、解除旧对象、关闭动画和会话。收到 `FX_BUSY` 时保留所有内存并重试。过期请求返回 `FX_STALE`。输出关闭或未知时调用 `zp_native_release`，成功后关闭会话，保留原厂显示。
3. 用控制器保留的页、选中行和滚动位置重新 `zp_open`，再提交首帧。画布尺寸必须与挂载目标一致。场景路径中未设置输出的旧调用仍用整个画布。每个并行输出单独持有会话、帧和场景双缓冲。直绘路径需提供有效输出，切换成功后重新绑定后端。
4. 通过[插件注册表](ui-plugins.zh-CN.md#事件分发)分发整页事件时，`zp_registry_input` 内部调用 `zp_output_input`，宿主无需重复发送。按键、拨轮适用于两路，EVF 不直接响应触摸。背屏以绘制使用的同一组边界反算，区域外结束手势不会激活边缘行。不同代次的事件直接消费。手势坐标若已由相机换算到逻辑平面，传入相应平面尺寸，避免重复转换。

[仅绘制原生控件](ui-plugins.zh-CN.md)时保留原厂事件入口。不要将触摸发送给单行绘制会话。

下例是固件仓库使用 `z8_present_native.h` 的场景提交片段，假设原厂合成器接收共享菜单平面。宿主需在首次打开前将实例和会话清零，并预备独立的场景缓冲区。

```c
ZpOutput panel;
if (!zp_output_menu(&panel, epoch, target)) return FX_ARGUMENT;
ZpOutput plane = {epoch, target, 720, 480, {0,0,720,480}};
FxResult rc = zp_native_retarget(native, session, previous, &plane);
if (rc != FX_OK) return rc;
if (!zp_open(session, plugin, current)) return FX_EMPTY;
return zp_native_present(native, page, session, current, now_ms);
```

单插件接入可直接用 `panel` 和采集时的代次调用 `zp_output_input`。宿主应在提交前复核当前所属页和目标。原厂导航和插件回复只可执行一次。

## 可选的取景叠层

[z8_output.h](../sdk/z8_output.h) 只提供屏幕、视口与事件路由。菜单可以独立使用，见[双屏输入测试](../tests/ui/test_output.c)。采用[主体叠层](../sdk/z8_focus.h)时再链接相应接口与插件。

以[十字框](../plugins/crosshair/z8_crosshair.h)为例，先用 `zp_output_focus` 写入 `ZfView` 的输出信息，再填同一帧的主体与选眼。线宽按输出像素计算。可在 `style_for` 中按 `view->output` 分别调整。将候选历史交给 `zf_render`，旧框清除请求属于旧输出和旧代次，只能在对应的独立透明层上执行。

[场景转换](https://github.com/YCX81/z8-extended/blob/feat/ui-framework/core/overlays/z8_focus_scene.h) 的 `zf_scene` 只接受同一代次、帧号及视口内的矩形。全画布输出传入整个画布，若原生层仅覆盖取景区则传入图像区域，转换器会扣除该区域的偏移。宿主需支持 `FX_SCENE_CAP_KEEP` 并启用 `exact_colors`。保留背景的命令不会清除旧框，宿主须先处理旧层损伤或重绘底层。提交失败时丢弃候选历史，保留原厂绘制。未接入可靠的逐帧数据和合焦状态时保持原厂行为。
