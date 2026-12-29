# 取景主体叠层与十字框插件

[叠层接口](../sdk/z8_focus.h) · [十字框插件](../plugins/crosshair/z8_crosshair.c) · [插件选项](../plugins/crosshair/z8_crosshair.h) · [插件测试](../tests/ui/test_focus_plugin.c) · [场景集成测试](https://github.com/YCX81/z8-extended/blob/feat/ui-framework/tests/ui/test_focus.c)

[双屏视口和切换](ui-output.zh-CN.md) · [保留背景的场景转换](https://github.com/YCX81/z8-extended/blob/feat/ui-framework/core/overlays/z8_focus_scene.h)

UI 接收已经选好的目标和本次显示事件的合焦状态。它负责绘制和清除，原厂或功能模块负责识别、选眼和测距。十字线表示宿主提供的眼部坐标。它不能证明测距点落在眼睛上。

## 按需链接

| 需要的能力 | 增加的源码 | 职责 |
| --- | --- | --- |
| 双屏呈现与输入 | [z8_present.c](../runtime/z8_present.c)、[z8_output.c](../runtime/z8_output.c) | 画布、视口、事件与显示代次 |
| 只读主体叠层 | [z8_focus.c](../runtime/z8_focus.c) | 验证快照、逐目标调用绘制回调、记录损伤 |
| 十字框样式 | [z8_crosshair.c](../plugins/crosshair/z8_crosshair.c) | 眼框配对检查、外扩、线条和配色 |
| C3.11 数据适配 | 固件仓库的 [z8_focus_subject.c](https://github.com/YCX81/z8-extended/blob/feat/ui-framework/modules/ai-af/ui/z8_focus_subject.c) | 从原厂结果提取显示快照，可由其他数据源替代 |

菜单可独立编译，双屏路由无需包含任何对焦头文件。本仓库的通用头文件位于 `sdk`，十字框头文件位于 `plugins/crosshair`。十字框可以仅使用宿主提供的 `ZfView`，不依赖菜单插件或机型专用数据库。当前按源码静态链接，默认固件不安装叠层。关闭插件时传入空指针，同时处理旧透明层的清除。

## 自绘主体标记

实现 `ZfPlugin.draw` 即可替换几何形状。[独立示例](../tests/ui/test_focus_plugin.c) 使用短横线标记目标，无需链接十字框或 AF 模块。每次回调接收只读视图、一个目标、临时画布及可选上下文。用 `zf_fill` 输出物理像素矩形和 RGB888 颜色。当前仅支持矩形组合，每帧共用 `ZP_COMMANDS` 个命令位置。

- 返回零或没有输出命令时，撤回本目标已生成的条带，保留相应原厂框。其他目标可继续自绘。
- 空矩形、视口外坐标、无效颜色或命令过多会使整批回退。宿主不得提交部分图形。
- 回调不能保留画布指针。宿主在回调期间持有上下文和快照，并在成功提交后决定要替换的原厂目标。
- 在 `z8-ui` 根目录运行 `bash tests/check.sh`，检查双屏路由、独立自绘和十字框注册。原生场景和机型适配测试见[联调步骤](ui-presentation.zh-CN.md#运行测试)。

## 十字框输入和样式

`ZfTarget.id` 是快照内唯一、非零的稳定目标编号。宿主将同一主体的脸、头、身体和已选眼放入同一条记录。空矩形表示该部位不可用。绘制优先采用脸，其次为头，最后为身体。缺少外框时不凭眼睛坐标推断外框。

`ZfView.selected_id` 表示相机选中的主体，0 表示无选中主体。仅当前主体的选中眼可画十字。如果眼睛和外框来自不同的数据包，填写 `eye_id` 与 `eye_frame`，两者必须同时匹配当前目标和 `frame_id`。同时置零表示宿主已在同一帧完成配对。无可靠配对时直接省略 `eye`。

下例在函数内构造一帧模拟输入，需包含 `z8_crosshair.h`。宿主应在提交前排除过期快照。

```c
ZfTarget subject = {
    .id = 42, .species = ZF_ANIMAL, .state = ZF_LOCKED,
    .head = {250, 100, 160, 110}, .eye = {300, 141, 12, 12},
    .eye_id = 42, .eye_frame = 55
};
ZfView v = {
    .generation = 1, .frame_id = 55, .selected_id = 42,
    .output = ZF_EVF, .width = 1280, .height = 960,
    .viewport = {0, 54, 1280, 852},
    .source_width = 1024, .source_height = 682,
    .targets = &subject, .count = 1
};
ZfCrosshair options = zf_crosshair_defaults;
options.style.locked_rgb = 0x50ff80;
ZfPlugin plugin = zf_crosshair;
plugin.mode = ZF_SELECTED;
plugin.context = &options;
ZfHistory history = {0};
ZpFrame frame;
ZfDamage damage;
int custom = zf_render(&history, &v, &plugin, &frame, &damage);
```

`custom` 为 1 时，`frame` 含有绘制指令。连续更新时请按下节步骤保留上一帧历史。

`ZF_NATIVE` 保留原厂显示，`ZF_SELECTED` 仅替换选中目标，`ZF_ALL` 尝试替换全部有效目标。十字框的 `plugin.context` 为空时使用默认样式。自定义时，在绘制期间保持 `options` 有效，使用可选的 `options.style_for` 回调按 ID 修改每个目标的样式副本。返回 0 时该目标仍由原厂绘制。设置 `bypass` 会跳过回调。

| 参数 | 默认值 | 说明 |
| --- | --- | --- |
| `idle_rgb` | `0xffff00` | 未合焦时的外框色，RGB888 |
| `locked_rgb` | `0x0000ff` | 已合焦时的外框色，RGB888 |
| `cross_rgb` | `0xffffff` | 十字颜色，独立于外框色和合焦状态 |
| `border` | 3 | 外框线宽，1 到 32 个输出像素 |
| `stroke` | 2 | 十字线宽，0 到 32 个输出像素。0 禁用十字 |
| `margin_16ths` | 3 | 脸和头按各轴长度的十六分之几外扩，范围 0 到 16。上侧加倍，身体不外扩 |
| `animal_margin_pct` | 0 | 选中动物眼并启用十字时保留的外扩百分比。100 与正常人脸留边相同 |

## 背屏、取景器和清除

坐标均采用左上原点、右下边界不含的矩形。将源图尺寸填入 `source_width / source_height`，将实际输出表面尺寸填入 `width / height`，当前图像区域填入 `viewport`。示例中的尺寸只用于说明。切换显示设备、裁切、画幅或变焦后应重新读取视口、更新源坐标和 `generation`。视口外不绘制，默认最小框为 12 像素。眼中心太靠近视口边缘时只画四边，十字不会移到框中心。

1. 每个同时存在的显示层独占一个清零的 `ZfHistory`。为本次提交复制一份 `next`，用 `zf_render(&next, &v, &plugin, &frame, &damage)` 构造指令。每次最多处理 26 个目标。
2. 即使返回 0，也要处理 `damage.clear`。其 `output / generation / width / height` 指向上一帧的表面。只清除该表面上插件独占的透明层，不要涂黑取景画面或清除其他控件。切换设备前仍需释放旧层。目标消失时传入空快照，关闭插件时传入空插件。
3. 按顺序在当前透明层提交 `frame.commands[0..used)` 的 `ZP_FILL` 矩形。普通菜单的整屏清底会遮住取景内容，不能直接复用。若已成功提交，保存 `next`，仅替换 `damage.handled` 中对应位置为 1 的原厂框。第 i 位对应本次快照的第 i 个目标，跨帧应以 ID 重新匹配。
4. 提交失败时回退到所有原厂框并清理插件层。如果设备只能整体开关原厂框，局部替换需要先由宿主实现按 ID 分派。

固件仓库的[十字框集成测试](https://github.com/YCX81/z8-extended/blob/feat/ui-framework/tests/ui/test_focus.c)包含多目标乱序、旧帧眼坐标、眼框收窄、边缘裁切、背屏与 EVF 切换、关闭和空帧清除。它验证命令和状态，实际显示路由与延迟需在设备上另测。

## 可选的 C3.11 主体数据适配

[只读适配器](https://github.com/YCX81/z8-extended/blob/feat/ui-framework/modules/ai-af/ui/z8_focus_subject.h) 根据[已有 ABI](https://github.com/YCX81/z8-extended/blob/feat/ui-framework/modules/ai-af/include/z8_subject_select_abi.h) 提取当前选中的一个主体。该模块默认未挂入相机服务。其他目标仍由原厂显示，通用绘制接口可以独立接收多目标快照。

宿主须提供在整个调用期间保持一致的只读 `z8_subject_db_t`，以及与当前显示帧对应的 `ZfSubjectSelection`。不得直接传入其他线程正在改写的数据库。帧号相同本身无法保证同步。宿主确认以下信息后才置 `valid=1`。

- 选中主体的 `group_id`、`generation_id`、已选部位 `selected_part_cat` 和 CV 帧号 `frame_id`。
- 当前图像在 CV 坐标系的宽高 `source_width / source_height`。若取景还经过裁切或放大，宿主需将返回的各矩形转换到实际可见区域的坐标系，再将该区域尺寸传给绘制接口。
- 真实合焦状态 `state`。仅接受 `ZF_IDLE` 或 `ZF_LOCKED`。主目标排名、识别置信度和跟踪收敛都不能代表合焦。

下例是固件宿主中的代码片段。假设源图与视口覆盖同一画面，`v` 已包含有效的显示尺寸、视口和显示层代次。

```c
ZfTarget t;
int ok = zf_subject_primary(db, &selection, &t);
v.frame_id = selection.frame_id;
v.source_width = selection.source_width;
v.source_height = selection.source_height;
v.selected_id = ok ? t.id : 0;
v.targets = ok ? &t : NULL;
v.count = ok ? 1 : 0;
ZfHistory next = history;
int custom = zf_render(&next, &v, &plugin, &frame, &damage);
```

适配器检查唯一的活动主目标、代次、组号、部位和槽位。原厂组号 0 有效，输出 ID 为组号加一。选眼时还要求人脸或动物头的左右眼槽与该组一致，眼中心在对应外框内，动物种类匹配。位置和尺寸可分别来自当帧有效检测或已收敛的当帧跟踪。预测、遮挡、漂移、过期和无法确认的配对均返回 0。它不会自行选择另一只眼或其他目标。

当 `custom` 为 0 时仍按上节清除上一帧叠层，保留所有原厂框。[主机测试](https://github.com/YCX81/z8-extended/blob/feat/ui-framework/tests/ui/test_focus_subject.c) 使用合成数据库验证读取、拒绝异常快照和旧框清除，未覆盖原厂帧同步或光学合焦信号的实际采集。

## 从识别提交到原厂透明层

动物头部仍是主目标时，原厂可以单独给出眼部显示框。此时可调用 `zf_subject_capture_osd_eye(db, width, height, frame, marker, &sample)`，传入同一帧的原厂眼框。这里的 `marker` 使用识别坐标系，字段依次为中心横坐标、中心纵坐标、宽、高。宿主需先确认本次显示包只有一个眼框，不能用检测候选代替。

允许多组同时出现，但必须恰好有一个主目标，活跃组数量须与数据库计数相符。C3.11 适配器只在主目标中查找子眼，并检查父子槽位、代次、位置与尺寸来源以及同帧有效性。原厂方框边长须等于眼部短边，长短边最多相差三个识别像素。投影仍使用完整的眼部矩形。只有一个子眼与方框中心和尺寸对应时才带出十字，主目标类别继续保留为头部。未匹配、匹配不唯一或来源失效时返回空快照，交回原厂绘制。眼框是否存在与合焦判定各自独立。

当识别提交和 GUI 绘制发生在不同的回调里时，使用 `ZfSubjectSample` 传递一份值拷贝。回调之间由宿主同步。不能跨任务保留识别库、部位槽或显示事件的指针。

1. 识别任务提交后，在当前数据库仍由调用方独占时调用 `zf_subject_capture(db, width, height, &sample)`。宽高是本次识别的输入尺寸。即使没有主目标也发布返回的空快照，避免继续显示旧目标。
2. GUI 收到本次原厂显示事件时，核对原厂确认的目标、对应的识别帧、代次、部位和有效取景区域。将结果写入 `ZfSubjectSelection owner`。只有可以证明当前绘制批次归该目标所有、合焦状态也来自本次事件时，才设 `owner.valid = 1`。不要从快照本身复制一份确认信息。半按快门、MF 中心框颜色、开启 AF-C 合焦显示都不足以证明合焦。
3. 读取当前屏幕的取景视口，分屏保留历史。绘制时仅把当前事件的合焦值传给插件。调用失败或某项不匹配时仍要处理旧透明层上的清除。原厂已自动管理的缓存和擦除由其原提交路径处理。

```c
ZfHistory next = history;
ZfDamage damage;
int replace = zf_subject_render(&sample, &owner, &output, &zf_crosshair,
                                &next, &frame, &damage);
```

宿主先验证透明层的可用空间、裁切区域以及这一批是否只含该主体。仅在提交成功后接受 `next` 并按 `replace` 决定是否替换原厂框。若主目标和其他框混在同一批且无法拆分，保留完整原厂批次。双屏切换和目标消失都应能恢复原有画面。仅眼睛移动时也要刷新十字，不能只比较外框宽高。

这些接口默认不挂接相机任务。主机用例检查快照脱离源数据库后的生命周期、双屏输出、同帧状态和失配清除。设备适配仍须独立验证原厂选眼和合焦事件。

### 识别和显示异步时的图像配对

固件仓库的 [z8_focus_timeline.h](https://github.com/YCX81/z8-extended/blob/feat/ui-framework/modules/ai-af/ui/z8_focus_timeline.h) 提供可选的 `ZfTimeline`。每条取景流用一份零初始化的队列，最多保留 12 份值拷贝。宿主负责串行访问和提供图像标识。若能直接获得硬件缓冲区的帧序号，优先把它与缓冲区代次一起用于配对。重复使用的缓冲区地址本身不能区分两次写入。

1. 在确认原厂主目标和子眼后，调用 `zf_timeline_push`，同时传入输出代次、非零图像标识、采集序号和快照。识别帧号可能重复，采集序号应能区分两次采集。每帧只采集一次的宿主可调用 `zf_timeline_publish`。
2. GUI 用准备呈现的图像标识和本次已核对的 `ZfSubjectSelection` 调用 `zf_timeline_resolve`。命中时把返回的两份值交给 `zf_subject_render`。几何来自对应图像，合焦状态取自当前事件。时间上限以传感器帧为单位。目标组、代次、部位、源尺寸和输出代次必须一致。
3. 失去目标、丢失归属或关闭取景流时调用 `zf_timeline_reset`。同一采集序号出现冲突、图像标识缺失或找不到未过期的同源快照时保留原厂绘制，并处理旧透明层的清除。不要外推眼心，也不要复用上次合焦状态。

该队列只处理提交前可见的图像。若硬件在提交后切换视频源，宿主仍需核对实际扫描时的图像和叠加层。测距格坐标独立于插件绘制。
