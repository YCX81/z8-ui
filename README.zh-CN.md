# z8-ui

**[Live Demo · 在线演示](https://ycx81.github.io/z8-ui/?lang=zh)** · 切换 H22 和 Slate，进入对焦模式并慢放进场动画。可点按屏幕，也可用方向键、Enter 和 Esc 操作。

[English](README.md) · **简体中文** · [框架设计](docs/ui-design.zh-CN.md) · [OpenVG 后端](docs/ui-backend.zh-CN.md) · [插件接入](docs/ui-plugins.zh-CN.md) · [宿主仓库](https://github.com/YCX81/z8-extended/tree/feat/ui-framework)

在电脑上设计、预览和打包尼康 Z8 菜单。编写独立界面包只需 Python 3，离线预览还需要 Bash 和 C11 编译器。测试使用 Clang 的 ASan 与 UBSan。

## 预览与打包

```sh
git clone https://github.com/YCX81/z8-ui.git
cd z8-ui
bash simulator/preview.sh plugins/h22/h22.json dist/h22.html
bash simulator/preview.sh plugins/slate/slate.json dist/slate.html
python3 -B tools/ui_pack.py plugins/h22/h22.json dist/FWEXT
python3 -B tools/ui_pack.py plugins/slate/slate.json dist/FWEXT
bash tests/check.sh
```

用浏览器打开生成的 HTML 文件，可切换页面、选择行、查看触摸命中区，拖动时间轴回放对焦模式页的进场动画。[离线预览器](simulator/README.md)用真实 C 运行时计算帧，使用合成菜单数据，浏览器字体和图标只作近似展示。

| 插件 | 可修改的源文件 | 交付形式 |
| --- | --- | --- |
| H22 | [菜单描述](plugins/h22/h22.json) | UI01.ZUI |
| Slate | [菜单描述](plugins/slate/slate.json) · [C 参考实现](plugins/slate/z8_slate.c) | UI04.ZUI |
| 扩展菜单行 | [原生 C 插件](plugins/extensions/z8_extensions.c) | 静态链接 |
| 十字对焦框 | [原生 C 插件](plugins/crosshair/z8_crosshair.c) | 静态链接 |

[存储卡包](docs/ui-pack.zh-CN.md)只含数据，两个示例覆盖横屏照片菜单和对焦模式页。相机需要已接入对应 ZUIP 版本的宿主。原厂固件和默认构建没有启用卡包加载。用户可按[背屏和 EVF](docs/ui-output.zh-CN.md)分别选择，缺包或页面不匹配时回退。

## 开发后端

- 先读[绘制约定](docs/ui-backend.zh-CN.md)，运行 `bash tools/check_backend.sh` 检查[最小示例](examples/marker.c)。后端只需 [SDK 头文件](sdk)，可直接调用 OpenVG。
- [运行时](runtime)负责界面合成、输入、注册、双屏选择、包校验、持久化和转场调度。[LVGL 9.6.1 移植](lvgl/openvg/README.md)和[弹簧与关键帧引擎](animation/README.md)仍待实现。
- [扩展菜单控制器、原厂画布、锁、时钟硬件及固件挂接](https://github.com/YCX81/z8-extended/blob/feat/ui-framework/docs/ui-integration.zh-CN.md)由固件仓库维护。分支通过 `ui` 子模块固定依赖提交。两个仓库同时开发时，从本仓根目录运行以下命令。

```sh
export Z8_UI_ROOT="$PWD"
git clone -b feat/ui-framework https://github.com/YCX81/z8-extended.git ../z8-extended
cd ../z8-extended
bash tests/ui/paint.sh
bash tests/ui/menu.sh check
```

## 来源

可移植代码从 [z8-extended 的 14de8b5](https://github.com/YCX81/z8-extended/tree/14de8b5495735d9058f72aba260f9f11a5f4d3ba) 拆出。H22 提供投稿设计的声明式适配，未包含原始固件和相机资源。许可证为 [GPL-3.0-only](LICENSE)。协作讨论见 [Issue #11](https://github.com/YCX81/z8-extended/issues/11)。
