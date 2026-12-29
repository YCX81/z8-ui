# 存储卡 UI 包

[菜单设置](ui-plugins.zh-CN.md) · [H22 源文件](../plugins/h22/h22.json) · [Slate 源文件](../plugins/slate/slate.json) · [打包工具](../tools/ui_pack.py) · [宿主接口](../sdk/z8_ui_pack.h)

## 打包现有界面

在 `z8-ui` 根目录使用 Python 3 标准库即可分别生成两份包，无需检出固件仓库。

```sh
python3 tools/ui_pack.py plugins/h22/h22.json dist/FWEXT
python3 tools/ui_pack.py plugins/slate/slate.json dist/FWEXT
```

H22 生成 `dist/FWEXT/UI01.ZUI`，Slate 生成 `dist/FWEXT/UI04.ZUI`。下发时每个界面只需对应的 ZUI 文件。扩展菜单行和十字框是静态 C 插件，见[接入范围](ui-plugins.zh-CN.md)。

## 安装、更新和卸载

这是一项供宿主接入的实验接口。宿主须支持所安装的 ZUIP 版本。默认正式构建未启用，原厂固件和只有静态注册表的旧构建不会读取这些文件。首次接入需要构建宿主，之后更换兼容的包只需更换文件。

1. 把单个 `UI04.ZUI` 或多份包复制到扩展使用的卡目录，例如 `FWEXT/UI04.ZUI`。解压后保持一层目录，保留原有文件。不要改包的文件名或覆盖 `UISET0.CFG`、`UISET1.CFG`。
2. 冷启动后，在「扩展设置 → UI 插件管理 → 背屏 / 取景器 EVF → 选择界面」用 OK 选择，再返回保存。两屏可以使用相同或不同的界面。扩展菜单行与十字框仍由各自开关管理。
3. 更新时替换同一编号的文件。卸载时只移走该包，再冷启动。若某屏选中的包缺失或失效，该屏使用原厂绘制，其他包和另一块屏保留。重新放回原编号可恢复选择。要永久取消，选「原厂」并保存。
4. 编号是持久身份。01 和 04–32 可用，02 和 03 留给行与取景叠层。两个包重号时请作者更换新包的编号并重新打包。旧编号被复用会继承原选择。不要在使用过程中热换卡或覆盖文件。

## 制作一份界面

只需 Python 3 标准库。将下列内容保存为 `mine.json`。示例仅接管对焦模式页，三项从下方上推。默认保留原厂拨轮，按 OK 使用当前项，点按使用命中项，左键请求返回。

```json
{
  "id": 5, "name": "Blue", "duration_ms": 180, "easing": "out_quad",
  "pages": {
    "focus": {
      "events": {"ok": "activate", "tap": "activate", "left": "back"},
      "layers": [
        {"op": "fill", "box": [0, 0, 720, 480], "color": "#102640"},
        {"op": "text", "box": [32, 15, 640, 44], "key": "title", "size": 32, "color": "#FFFFFF"},
        {"source": "rows", "op": "fill", "when": ["selected"], "box": [20, 72, 680, 96], "step": [0, 120], "from": [0, 36], "size": 12, "color": "#265DA0"},
        {"source": "rows", "op": "text", "box": [40, 94, 600, 52], "step": [0, 120], "from": [0, 36], "key": "label", "size": 32, "color": "#FFFFFF"},
        {"source": "rows", "op": "hit", "when": ["!disabled"], "box": [20, 72, 680, 96], "step": [0, 120], "from": [0, 36], "key": "item"}
      ]
    }
  }
}
```

```sh
python3 tools/ui_pack.py mine.json dist/FWEXT
```

示例生成 `dist/FWEXT/UI05.ZUI`。宿主提供字体、图标和动态文本，包内没有任意程序、外部库或地址。CRC32 检测传输错误，不证明作者身份。

有 Bash 和 C11 编译器时，可用 `bash simulator/preview.sh mine.json dist/mine.html` 生成[离线预览](../simulator/README.md)。在浏览器中切换选中行、查看命中区并回放入场动画。预览使用模拟菜单和本地字体，实体输入和显示时序需另行验证。

## 页面、图层和事件

每个包至少实现 `photo` 或 `focus` 之一。宿主须把实际页号映射为运行时的照片菜单 `0x19` 或对焦模式 `0x88`。当前画布为 720 × 480，照片菜单最多七行可见，对焦模式固定三行。界面名称为 1 至 18 个字符，可使用工具允许的英文、数字、中日文字和少量标点，首尾不能有空格。

| 字段 | 含义 |
| --- | --- |
| `source` | 默认 `once`。可选 `rows`、`parents`、`tab0` 至 `tab6`。相邻同源层按行成组重复。子页缺少所需父页快照时回退。 |
| `op`、`key` | `fill` 绘制矩形。文本 `text` 可配 `label value title position tab_name`。图标 `icon` 可配 `icon tab_icon back arrow tick`。命中区 `hit` 配 `item return tab`，最上层优先。 |
| `box`、`step` | 终点矩形 [x, y, 宽, 高]。每行偏移 [dx, dy]。所有端点及重复项必须在画布内。 |
| `from`、`track` | 起点相对终点偏移 [dx, dy]。命中区单独指定相同偏移。`once` 可用 `track` 按光标比例增加横坐标和宽度。 |
| `size`、`align`、`color` | 圆角半径、字号或图标尺寸。字号 8–64，资源须受宿主支持。文本对齐为 `left center right` 之一，颜色用 #RRGGBB。 |
| `when` | 条件同时成立才绘制。`selected disabled checked link value icon` 可加 ! 取反。当前光标与已确认项分别为 `selected` 和 `checked`。 |
| `duration_ms`、`easing` | 0–2000 毫秒，曲线支持 `linear out_quad out_cubic`。宿主调用转场后生效，当前试验宿主仅在子页进入时启动。 |

`events` 把 `up down left right ok cancel rear_dial front_dial press drag release abort tap` 映射到 `default consume activate back previous next move scroll prev_tab next_tab`。未声明的键盘事件沿用默认动作。自绘页面的指针手势由框架捕获，点击默认激活命中项。禁用项、过期页面和旧屏幕的事件沿用框架校验。自定义响应是动作请求，实际可用范围取决于宿主转发的事件和支持的动作，不能通过 UI 包直接控制硬件。

### 双拨轮与触摸

下面这组绑定让后拨轮按方向逐项移动，前拨轮由包消费，左右键负责返回与确认。把它放在需要接管的页面内，其他页面保持各自的映射。

```json
{ "events": {
  "up": "previous", "down": "next", "left": "back", "right": "activate",
  "rear_dial": "move", "front_dial": "consume",
  "ok": "activate", "tap": "activate", "drag": "scroll"
} }
```

- 老包的 `dial` 和 `rear_dial` 同义，同一页不能同时声明。每个拨轮事件携带有符号的一格步长。未绑定的前拨轮交给原厂。仅在明确绑定非默认前拨轮动作时，工具生成 ZUIP v2。旧宿主会跳过 v2 文件。
- 触摸按背屏物理像素输入，框架根据当前视口换算到画布坐标。按下和松开须命中同一可用项，且移动未超过任一轴 8 个画布像素，才生成 `tap`。拖动的 `steps` 是增量，向上为正。EVF 不接收背屏手势。切屏后须重新按下。

## 宿主实现

下例在存储任务中先扫描卡包，再注册扩展菜单行和十字框。宿主提供读卡函数和一块寿命覆盖本次挂载的 `Catalog` 存储。加载完成后再把注册表及其依赖一起发布给 GUI，按[双屏路由示例](ui-plugins.zh-CN.md#统一注册与双屏路由)启用本屏选择。

```c
#include "z8_ui_pack.h"
#include "z8_extensions.h"
#include "z8_crosshair.h"

typedef struct {
    ZuPack packs[ZP_MAX_PLUGINS - 2];
    ZpRegistration rows[ZP_MAX_PLUGINS];
    ZpRegistry registry;
} Catalog;

int scan_catalog(Catalog *c, ZuRead read_pack, void *ctx) {
    if (!c || !read_pack) return 0;
    unsigned n = zu_scan(c->packs, c->rows, ZP_MAX_PLUGINS - 2, read_pack, ctx);
    c->rows[n++] = (ZpRegistration){.id=2, .scope=ZP_ROW, .page=0x05D5,
                                    .plugin=&zp_extensions_row};
    c->rows[n++] = (ZpRegistration){.id=3, .scope=ZP_OVERLAY,
                                    .overlay=&zf_crosshair};
    return zp_registry_init(&c->registry, c->rows, n);
}
```

- 宿主在固件仓库启用[原生管理页](https://github.com/YCX81/z8-extended/blob/feat/ui-framework/core/ui/plugin_page.c)，链接本仓库的[卡包运行时](../runtime/z8_ui_pack.c)。接入输入时另链接 [z8_controls.c](../runtime/z8_controls.c)，遵循[事件分发](ui-plugins.zh-CN.md#事件分发)。在存储线程准备新的一组 `ZuPack` 和 `ZpRegistration`，调用 `zu_scan`。回调按编号读文件，最多读取 4177 字节，保留最后一字节用于拒绝过长文件。返回实际长度，缺失或出错返回 0。不要在 GUI 绘制线程读卡。
- 表的前 N 项是成功加载的包，追加静态行和叠层后调用 `zp_registry_init`。向 GUI 一次性发布完成的表。运行期间存储地址和内容保持不变，不覆盖正在使用的包。30 个包需约 126 KiB，建议按宿主预算显式预留，避免放在小栈上。
- 保存使用原有双槽。以 `zp_store_mask` 和注册表可用位的交集更新每块屏。先检查安全旁路，再查页。匹配到包时由 `zu_open` 打开，传入 `view->items` 所指的可写行数组并额外留八项。`zu_open` 在数组末尾追加返回和七个分类目标，重新打开前应恢复真实行数。`ZuModel` 与行数组的生命期覆盖当前会话。先合成和检查所有资源，再提交到原生渲染器。未支持的资源或超限回退原厂。
- v1 和 v2 最多 128 层，每帧上限 160 条绘制命令及 24 个命中区。80 字节头包含版本、ID、曲线、页掩码、时长、层数、CRC32、UTF-16LE 名称和两个事件表。名称最多 18 个 UTF-16 编码单元，末尾保留零。头部第 54、55 字节（从 0 开始）在 v1 中为零，v2 分别存放照片页与对焦模式页的前拨轮动作。每层 32 字节。所有多字节字段按小端读取，CRC32 覆盖整包，计算时将自身四字节置零。格式与运行时校验分别见打包工具及 [C 读包器](../runtime/z8_ui_pack.c)。
- 在 `z8-ui` 根目录执行 `bash tests/check.sh`，比较 Slate 静态版与卡包版的绘制命令、命中区和事件。另起进程验证 H22 与 Slate 的双屏选择、缺包、截断及恢复。它不覆盖相机的介质驱动、实体按键或显示时序。

## 整机仿真覆盖范围

此前在 Z8 C3.11 的 QEMU 11.1.1 实验宿主中，同一份镜像读取了 H22 和 Slate 两个独立数据包。两次反向配置后分别冷启动，背屏和 EVF 均恢复原选择。分别移走一个包后，缺包屏的照片页与原厂基线逐像素一致，另一屏与完整卡的截图一致。测试还覆盖了对焦模式页的进入转场、取消、选项确认和确认后重开。另用修改过事件表的 Slate 包验证前拨轮移动和右键拦截。

方向键和拨轮经仿真 MCU 进入菜单。触摸坐标从菜单输入边界注入，验证了背屏的命中、拖动、松开和原厂动作执行。测试范围限于简体中文横屏的照片菜单与对焦模式页。尚未验证实体触摸控制器、其他页面和实机。实验宿主、投稿素材与固件镜像不随本仓库分发。
