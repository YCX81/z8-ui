# 菜单页面与事件插件

[总体设计](ui-design.zh-CN.md) · [菜单表](https://github.com/YCX81/z8-extended/blob/feat/ui-framework/docs/ui-framework.zh-CN.md) · [插件接口](../sdk/z8_present.h)

[OpenVG 直绘后端与刷新调度](ui-backend.zh-CN.md)可独立于场景命令使用。

[插件接入范围](ui-plugins.zh-CN.md) · [背屏与 EVF](ui-output.zh-CN.md) · [取景对焦框](ui-focus.zh-CN.md)

本仓库的 [SDK](../sdk) 和 [运行时](../runtime) 支持独立主机测试。选择静态 C 插件时，回调按受信代码处理，命令和坐标检查不能隔离任意 C 代码。[存储卡 UI 包](ui-pack.zh-CN.md)仅提供数据。固件默认沿用原菜单，需接入相应宿主才能启用插件和读卡。

## 先实现一个行为

下面的小插件只反转后拨轮方向，由注册表指定生效页面。保存为 `reverse.c` 后，在本仓库根目录用 `cc -std=c11 -Isdk -fsyntax-only reverse.c` 检查。控制器将 `ZP_MOVE` 解释为相对焦点移动，收到 `ZP_DEFAULT` 时只调用一次原有处理函数。

```c
#include "z8_present.h"

static ZpReply reverse_dial(const ZpView *v, ZpEvent e, uint16_t id) {
    (void)v;
    if (e.kind != ZP_REAR_DIAL || e.steps == INT16_MIN)
        return (ZpReply){ZP_DEFAULT, 0, 0};
    return (ZpReply){ZP_MOVE, id, -e.steps};
}

const ZpPlugin format_dial = {
    .abi = ZP_ABI,
    .event = reverse_dial
};
```

插件按需要填写回调。

| 接口 | 插件可以做什么 | 未提供时 |
| --- | --- | --- |
| `accept` | 核对页号、模式、语言、方向、尺寸和必要控件 | 接受宿主已筛选的页面 |
| `color` | 按控件编号、角色和状态返回 RGB888 | `zp_color` 原样返回宿主传入的颜色 |
| `compose` | 生成整页指令，用 `zp_hit` 注册自制布局的触控区域 | 宿主继续原生绘制 |
| `event` | 定义按键、拨轮、触摸的语义 | 默认按键透传。自制布局上的有效点击按命中编号请求激活 |
| `duration_ms`、`ease` | 指定转场时长和进度曲线 | 时长为零时立即结束，未指定曲线时线性插值 |

`ZP_FILL` 用 `size` 指定圆角半径。`ZP_TEXT`、`ZP_ICON` 使用宿主定义的资源编号。`ZP_WIDGET` 用行编号请求宿主绘制整个控件。宿主必须能解析相应资源，无法绘制时整页回退。仅配色时由原生控件的绘制入口调用 `zp_color`。当前没有通用的机内文字栅格器，也没有自动修改原厂控件的内存。

## 控制器接入顺序

下面按原生场景路径说明。`zp_open`、`zp_compose`、`zp_input` 和 `zp_close` 在本仓库的 [z8_present.c](../runtime/z8_present.c) 中。菜单绑定、页面提交与卸载使用固件仓库的适配器。直绘路径直接使用 [后端回调](ui-backend.zh-CN.md)，无需准备两组场景命令。

1. 在无卡、扩展休眠、安全旁路时跳过初始化。每个页面实例有独立的 `ZpSession` 和非零 `generation`。页面、可见结构、语言或模式变化时先结束旧实例并分配新编号。一次调用内模型保持只读，可通过 `local` 保存宿主分配的页面状态。
2. 表驱动扩展菜单可用 [zp_menu_bind](https://github.com/YCX81/z8-extended/blob/feat/ui-framework/core/ui/z8_present_menu.h) 把当前快照映射为 `ZpView`。每个声明行必须指定非零唯一编号，包括暂时隐藏的行。编号随功能保留。维护者增删或重排行时也要同步维护编号表。原厂页面还需要独立的结构校验和事件适配。扩展视图编号和原厂页号分属不同作用域，宿主先按作用域筛选插件。
3. 调用 `zp_open`。拒绝时直接走默认实现。需要转场时调用 `zp_transition`，在刷新回调里传入同一单调毫秒时钟。进度范围为 0 到 1024。仅改动画可调用 `zp_progress` 驱动原生对象。转场结束后停止额外刷新。插件绘制函数不得执行设置动作。
4. 使用 [zp_native_present](https://github.com/YCX81/z8-extended/blob/feat/ui-framework/core/ui/z8_present_native.h) 提交自制页面。每个实例独占一个清零的 `ZpNative` 和两组互不重叠的 `FxScene` 存储区。分别提供 `commands`、`capacity`、`data`、`data_capacity`，以及资源解析器 `raster`。从 GUI 锁外串行调用。框架先在后台缓冲区生成并验证整帧，再挂载并提交给已有的原生 GUI / OpenVG 适配器。返回 `FX_EMPTY` 时保持默认绘制。资源不足、过期或提交失败时走恢复流程。
5. 多插件宿主按[事件分发](ui-plugins.zh-CN.md#事件分发)使用 `zp_registry_input`。单独测试时可将成功显示的 `frame` 传给 `zp_input`。直接调用 `zp_input` 时触控坐标使用页面逻辑像素，右边和下边不含在命中范围内，后添加的区域优先。拖动超过 8 像素后松手不会追加点击。原生几何下插件要在按下时决定是否接管整段手势。对话框、提交、取消和设置权限由宿主处理。`zp_menu_press` 仅对有效的激活请求调用现有的 `z8ui_press`。
6. 页面销毁前取消手势，调用 `zp_native_release` 并确认成功，再 `zp_close`。返回 `FX_BUSY` 表示原生对象仍可能被引用，应保留缓冲区和实例，待宿主重试卸载。发生错误时禁止重放已提交的业务动作。

## 运行测试

在 `z8-ui` 根目录运行 `bash tests/check.sh`。其中[注册表测试](../tests/ui/test_registry.c)检查插件匹配与事件路由，[双屏测试](../tests/ui/test_output.c)检查视口、触摸和显示代次。

要联调原厂适配器，在 `z8-extended` 的 `feat/ui-framework` 分支根目录使用固定版本。

```sh
git submodule update --init -- ui
bash tests/ui/menu.sh check
bash tests/ui/paint.sh
```

若两仓目录并列，可在同一固件仓库根目录指定本地开发版，无需更改子模块记录。

```sh
Z8_UI_ROOT="$PWD/../z8-ui" bash tests/ui/menu.sh check
Z8_UI_ROOT="$PWD/../z8-ui" bash tests/ui/paint.sh
```

[菜单测试](https://github.com/YCX81/z8-extended/blob/feat/ui-framework/tests/ui/test_present.c) 用“实况格式”检查行绑定、输入、可逆动画、旁路和资源溢出。[显示测试](https://github.com/YCX81/z8-extended/blob/feat/ui-framework/tests/test_display_cleanroom_host.c) 走已有的原生显示驱动，使用主机替身模拟 ROM 函数，检查双缓冲和 OpenVG 失败后的菜单重绘。它们没有测量机内帧率、触摸延迟或内存上限。
