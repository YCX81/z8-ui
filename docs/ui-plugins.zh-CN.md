# 按范围接入 UI 插件

[整体设计](ui-design.zh-CN.md) · [整页呈现](ui-presentation.zh-CN.md) · [显示和输入](ui-output.zh-CN.md) · [取景叠层](ui-focus.zh-CN.md)

本仓库提供[存储卡 UI 包](ui-pack.zh-CN.md)和静态 C 插件。原厂输入采集、页面挂载与显示驱动由 `z8-extended` 提供。正式构建默认沿用原厂绘制。接入前先确定每个控件的输入归属和回退单位。

| 改动范围 | 接口 | 由谁处理输入 | 回退单位 |
| --- | --- | --- | --- |
| 扩展菜单的单行 | [`zp_extensions_row`](../plugins/extensions/z8_extensions.h) | 原有菜单控制器和原厂控件 | 当前行 |
| 整页、浮窗、控件布局和转场 | [`ZpPlugin`](../sdk/z8_present.h) | 宿主选择事件入口，插件可处理按键、拨轮和手势 | 页面会话 |
| 取景框和十字 | [`ZfPlugin`](../sdk/z8_focus.h) 和 [`zf_crosshair`](../plugins/crosshair/z8_crosshair.h) | 取景服务保留选择、跟踪和测距 | 单个目标，绘制错误时整批 |

## 从菜单选择界面

启用管理页的宿主提供「扩展设置 → UI 插件管理 → 背屏 / 取景器 EVF → 选择界面」。每块屏选一套整页界面，按 OK 后星号标记当前选择，返回后选「保存配置」。一次保存包含两屏设置及全局旁路。退出菜单会保留本次修改，未保存就重启会读回上次保存的配置。

| 操作 | 界面 | 扩展菜单行和十字框 |
| --- | --- | --- |
| 选择一套界面 | 只接管该屏受支持的页面，其余沿用原厂 | 保持各自开关 |
| 选择「原厂」 | 只取消该屏的整页替换 | 保持各自开关 |
| 该屏「恢复原厂」 | 清除该屏选择，另一屏不变 | 关闭该屏的两项附加功能 |
| 全局安全旁路 | 两屏都用原厂，保留选择，管理页仍可用 | 暂停两屏的附加功能 |

摘要中 `+2` 表示同时打开两个附加功能。管理页由原生菜单控制器处理，宿主的启动安全模式优先于所有用户选择。

## 作者如何增加一套界面

使用[数据包](ui-pack.zh-CN.md)可独立发布界面，不必为每个方案重编宿主。下列步骤用于直接编入宿主的 C 插件。

1. 参考 [Slate](../plugins/slate/z8_slate.c) 实现 `ZpPlugin`。可自定义布局、控件、转场和事件，保留原厂的设置动作。Slate 演示照片拍摄菜单和对焦模式子页，使用 720 × 480 逻辑画布。宿主提供真实条目和文字资源，资源 500 是标题，501 是子页位置。
2. 把插件编入宿主，在注册表增加一条带 `name` 的 `ZP_PAGE`，用 `page` 或 `match` 指定接管页面。菜单自动按注册顺序列出带名称的整页插件，每页最多 11 套，背屏和 EVF 分开翻页。仅需更改作者插件和宿主注册表。
3. 为每套界面分配跨版本稳定的 ID。管理页使用 1、4 至 32 表示最多 30 套界面，2、3 留给扩展菜单行和十字框。不要把已删除方案的 ID 分给另一套界面。方案暂缺时该屏显示原厂，仍可更改另一屏并保存。装回原 ID 后恢复选择。主动选「原厂」再保存可清除缺失方案的选择。

## 统一注册与双屏路由

[注册表](../sdk/z8_registry.h) 只保存宿主提供的只读表指针和两路开关，不分配内存。插件编号固定在 1 到 32 之间，每个编号占掩码中的一位。表和回调至少要存活到最后一个事件处理完毕。无卡、扩展休眠或安全旁路时，宿主直接使用原厂入口，跳过注册和匹配。

下面是仅使用静态 C 插件的注册表，示例只依赖本仓库。头文件搜索目录为 `sdk`、`plugins/slate`、`plugins/extensions` 和 `plugins/crosshair`。每块屏幕的状态、输出和缓冲区分别由宿主保存。

```c
#include "z8_registry.h"
#include "z8_extensions.h"
#include "z8_crosshair.h"
#include "z8_slate.h"
#include "z8_plugin_store.h"

enum { EXT_ROWS = 2, CROSSHAIR = 3, SLATE = 4 };

static int photo_page(uint16_t page) {
    return page == 0x19 || page == 0x88;
}

static const ZpRegistration table[] = {
    {.id=SLATE, .scope=ZP_PAGE, .match=photo_page, .plugin=&zp_slate, .name=u"Slate"},
    {.id=EXT_ROWS, .scope=ZP_ROW, .page=0x05D5, .plugin=&zp_extensions_row},
    {.id=CROSSHAIR, .scope=ZP_OVERLAY, .overlay=&zf_crosshair}
};

int init_ui(ZpRegistry *registry) {
    return zp_registry_init(registry, table, sizeof table / sizeof table[0]);
}

int update_ui(ZpRegistry *registry, const ZpStore *store) {
    uint32_t word = zp_store_effective(store);
    return zp_registry_set(registry, ZP_LCD, zp_store_mask(word, ZP_LCD) & registry->available) &&
           zp_registry_set(registry, ZP_EVF, zp_store_mask(word, ZP_EVF) & registry->available);
}
```

- 要让用户从卡上选择 [H22](../plugins/h22/h22.json) 和 [Slate](../plugins/slate/slate.json)，改用 `zu_scan` 生成整页条目，再追加上例中的行与叠层。卡上的 Slate 和静态版都使用 ID 4，只能保留其中一份。扫描示例见[包格式与宿主接入](ui-pack.zh-CN.md#宿主实现)。
- 初始化成功后两路默认全关。重复编号、错误 ABI、单行插件声明事件回调等会使整表初始化失败。宿主保持原厂界面。`zp_registry_set` 替换指定输出的完整掩码。写入 0 关闭该屏全部插件，未注册的位会使本次更新失败并保留旧值。
- 在所属线程串行修改掩码、匹配和分发。切换前停止对应的绘制，取消按下中的手势，释放旧对象后再按新设置重绘。关闭取景叠层也要提交旧层清除。注册表不持有显示对象，不会自动修改相机设置或重绘。
- 菜单按 `zp_registry_match(registry, output->target, scope, view->page)` 选出候选。使用确切页号或不修改状态的 `match` 谓词。宿主先统一页号的来源，避免把扩展菜单内部的视图编号当作原厂页号。取景单独查 `ZP_OVERLAY`，页号固定为 0，返回的 `overlay` 由取景适配器按约定解释为 `const ZfPlugin *`。
- 没有匹配、同一页被多个插件认领、整页与单行重叠，或同一取景层出现多个候选时，返回空指针，当前范围保留原厂绘制。匹配成功后仍须用实际视图调用 `zp_open` 或插件专用的打开函数。检查失败直接回退，不尝试第二个插件。

## 宿主接入与保存

管理页默认关闭。启用 `Z8_UI_PLUGIN_MANAGER` 的宿主须统一编译菜单和 [管理页](https://github.com/YCX81/z8-extended/blob/feat/ui-framework/core/ui/plugin_page.c)，链接[存储控制器](../runtime/z8_plugin_store.c)和[配置编解码](../runtime/z8_plugin_settings.c)，提供 `zp_menu_registry()` 与 `zp_menu_store()`。注册表在呈现管理页前初始化一次。管理页应排除在可替换页面之外，以便恢复。

单个卡工作线程通过 `ZpStorage` 读写 `UISET0.CFG` 和 `UISET1.CFG`。挂载时调用 `zp_store_load`，工作循环调用 `zp_store_flush` 处理保存请求，移除卡或重新探测前调用 `zp_store_detach`。宿主检查介质代次，避免把旧卡请求写到新卡。每槽 32 字节，保存前复读两槽、写另一槽、回读校验代次与内容。两槽均不可用时使用原厂。文件只保存选择和旁路，不包含可执行代码。

GUI 线程取一次有效配置，再同步两屏。待写期间锁定本次选择，失败时可重试。编解码层保留缺失 ID，应用前才按注册表过滤。上例假设所有整页插件均有名字，且遵守管理页的 ID 分配。关闭旁路时重新应用保存的选择。

## 事件分发

1. 输入到达时，用 `ZpTicket ticket = zp_registry_ticket(registry, output, ZP_PAGE, view);` 记录输出、页号、显示与页面代次、旁路状态及本屏菜单配置版本。与原始事件一起入队。跨线程采集时由宿主同步状态，避免与配置更新并发读写。
2. 处理时调用 `zp_registry_input(registry, output, ticket, session, view, frame, event)`。使用最近一次已提交的帧，坐标为实际输出像素。切屏、页面变更或本屏菜单开关变化后，旧事件被消费。只改另一块屏或取景叠层不会中断当前页面手势。切屏要更新 `output->epoch`，重建页面或替换注册表要更新 `view->generation`。
3. 仅活跃且匹配的整页会话接收插件事件。当前的单行事件返回 `ZP_DEFAULT`。失效会话保留原厂输入，已被插件捕获的手势在结束时消耗掉剩余事件。收到 `ZP_DEFAULT` 只调用一次默认处理，`ZP_CONSUMED` 直接结束。其他回复由控制器检查目标和权限后执行一次，不再重放原事件。

### 原厂菜单输入适配

[输入适配器](../sdk/z8_controls.h) 提供两种入口。宿主应在原厂分派之前调用，使用返回的动作请求。有原始事件时只走对应入口，避免再次调用 `zp_registry_input`。

- `zp_menu_control` 接受 C3.11 菜单已解码的方向、OK、前后拨轮事件。其他事件继续交给原厂。处理 `ZP_ACTIVATE` 时，先用项目 ID 在当前原厂描述表中核对目标，确保目标可用。隐藏行会改变可见索引，不能用它直接访问原厂行。
- `zp_menu_touch` 接受背屏按下、移动、松开和中止事件，拒绝外部直接发送的点击。为触摸屏保留一份零初始化的 `ZpTouch`，每次输入均携带采集时的票据。切屏、换页或替换插件时先中止旧会话的手势再关闭，更新代次。触摸控制器的采集由宿主提供。
- 扩展行、十字框和未接管的页面保留原厂控制。编译此运行时不会自动安装相机回调。

## 扩展菜单

[Issue #11](https://github.com/YCX81/z8-extended/issues/11) 的第一阶段保留行序、文本、焦点、滚动、动作、确认和安全旁路。当前[扩展菜单行插件](../plugins/extensions/z8_extensions.c)使用场景命令。接入 LVGL 等自定义绘制后端时，参见[OpenVG 直绘与调度](ui-backend.zh-CN.md)。

1. 宿主只在受支持的列表行绘制入口尝试插件。旁路时直接调用原厂，不分配插件资源。帮助、未适配页面和无效行保持原状。
2. 从已绑定的原厂控件构造 `ZpView`。设置 `page = 0x05D5`，有效代次，尺寸 632 × 56，`count = 1`。唯一的 `ZpItem` 使用该行 ID、已含动态值的本地化文字资源和灰显标记。选中时 `focus` 取该行 ID，否则为 0。`zp_menu_bind` 构造的整页视图不能直接传入。
3. 用临时会话调用 `zp_open` 和 `zp_compose`，再由固件仓库的 [`zp_scene`](https://github.com/YCX81/z8-extended/blob/feat/ui-framework/core/ui/z8_present_scene.h) 转换为原生场景。提前检查文字、缓冲区和边界。提交时只更新原行矩形，保留相邻行和滚动条。任一步失败都调用原行绘制函数恢复该行。结束后关闭会话。
4. 单行会话不接收 `zp_input` 或 `zp_output_input`。整页自绘会话即使没有命中区也会消费触摸。原厂继续处理触摸、按键、拨轮和所有设置动作。行绘制回调内不另挂页面、不重复获取 GUI 锁、不启动动画时钟。

## 整页与浮窗

整页插件可以自己定义命中区、事件和过渡曲线。作者只需实现要改变的部分。插件返回动作意图，宿主验证对应控件仍可用，再执行一次动作。切换到 EVF 时按[输出代次](ui-output.zh-CN.md)取消旧手势、更新视口并恢复选中行。资源不足时回到原生页面，保留功能设置。

[H22 卡包](../plugins/h22/h22.json)使用独立的页面会话，仅声明照片菜单和对焦模式页。它不会接管扩展菜单。

## 取景叠层

通用菜单呈现和双屏路由可以独立于主体数据和十字插件编译。可选的 [AF 适配器](https://github.com/YCX81/z8-extended/blob/feat/ui-framework/modules/ai-af/ui/z8_focus_subject.h) 只生成只读快照。叠层按目标调用绘制接口，并记录上一帧待清除的区域。十字插件决定样式与几何。它不选择主体、不推断合焦状态、不控制镜头。禁用或缺少插件时，宿主清理旧叠层并恢复原厂框。

在 `z8-ui` 根目录运行 `bash tests/check.sh`。[注册表测试](../tests/ui/test_registry.c) 使用测试整页插件和实际扩展行、十字插件，覆盖双屏 64 种开关组合、冲突、事件过期、触摸透传和旧层清除。原厂行绘制和主体数据适配的测试在固件仓库执行，见[联调步骤](ui-presentation.zh-CN.md#运行测试)。主机测试不覆盖物理显示或触控硬件。
