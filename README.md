# visor

visor 是一个跨宿主 GUI 框架，配套的取模工具能把汉字与图片转成点阵数组。我们用 C++23 编写框架，禁用异常和 RTTI，基础库选用 aex。你可以先在桌面上运行示例。我们还在为裸机 MCU 的单色 OLED、SPI 彩屏和 Cinux（作者的 x86-64 教学操作系统）适配同一套 GUI 核心，计划用它来写取模工具的界面。

这是一个从零教学工程：不 fork 现成仓库当起点，正文就是框架从零搭起来的过程本身，配[中文跟跑教程](document/tutorials/01-skeleton.md)。我们按批次推进，每批测试全部通过才算完成，批与批的推进记录收在[教程目录](document/tutorials/README.md)。

## 适不适合你

visor 面向想看一个跨宿主 GUI 框架如何从零搭起来的读者。想直接拿一个能用的 GUI 库，成熟方案更多，visor 的价值在每一层为什么这样设计。读教程需要 C++ 基本语法与命令行经验，不需要 GUI 或嵌入式背景。

## 现在有什么

框架已经能在 PC 上离屏跑通完整一轮管线：事件进，状态变，像素出。

- 构建与验证骨架。CTest 统一跑测试，验收脚本把九道检查（普通构建、ASan/UBSan、TSan、格式、静态检查、取模工具独立构建、no-void-cast 强转拒绝、Doxygen 头文件地板、构建守卫）合成一条命令。
- 基础词汇库。`Point`/`Size`/`Rect` 几何模板按半开区间语义处理矩形，`BitRange`/`BitMask`/`Bitmap` 位操作库自 Cinux 移植，1bpp 位布局画布行主序、MSB 在前。
- 事件与时间。指针与键盘的按下、抬起、移动事件用 `std::variant` 承载，宿主表提供显示提交、事件读取、毫秒时钟与拉起程序四口，核心经表旁的判空自由函数拉取，空表不终止。
- 控件层。你可以用 `HBox` 和 `VBox` 排列 `Button`、`Checkbox`、`Label`、`Slider`、`TextBox`、`RadioGroup`、`Dropdown` 和 `Knob` 等控件。`Label` 按文本尺寸调整边界，`Knob` 的指针在 270 度范围内跟随拖动，按住方框的四角也能拖动。布局变化或下拉框展开时，`set_bounds` 会请求重画新旧两个区域。你还可以用 `set_theme` 切换控件树的主题，用 `fill_rounded` 分别指定四个角的半径。
- 键盘与指针操作。你可以按 Tab 切换焦点，用方向键调整单选组和下拉框，按 Enter 或空格键激活按钮。你按下鼠标左键后，`InputRouter` 会把拖动事件交给最初按下的控件，只有在它的范围内松开才算点击。未按下鼠标键时，指针所在的控件接收悬停事件。运行循环每轮最多处理一个键盘事件，键盘按键的按下和抬起分属不同轮次。`Widget` 树按先序绘制，按相反顺序查找指针命中的控件。
- 键码。你在接入键盘时，需要把方向键映射到 visor 定义的键码，以避开可打印 ASCII 的范围。按钮接受同一个空格键的两种编码：空格字符的码点 32 和 evdev 键码 57。除了上面提到的按键，核心还识别 Esc 和 Backspace，其余键码由宿主与控件解释。
- 鼠标按键编号。visor 用 1 表示左键、2 表示中键、3 表示右键。evdev 和 Wayland 适配器原来把右键映射为 2、中键映射为 3。如果你依赖旧编号，请改用 `kPointerMiddle` 和 `kPointerSecondary` 分别判断中键和右键。接入 Cinux 时，请给每条输入流各建一个 `visor::host::cinux::WireState`，从空状态开始，逐条调用 `translate_event(state, wire)`。松开按键时，只有结合这条流之前的按键状态，才能判断松开的是哪个键。
- 绘图基元。你可以用 `visor/ui/shapes/shapes.hpp` 里的函数画折线、圆弧、椭圆、扇形和多边形。要把图形放进控件树，可以用 `Rectangle` 画带圆角和内边框的面板，用 `Separator` 画水平或垂直分隔线，用 `Image` 显示已经解码的像素。
- 位图与字形。你可以用 `visor::draw::PixelSource` 借用 `Mono1`、`RGB565` 或 `XRGB8888` 像素。对取模工具生成的点阵数组，先组装 `MonoBitmap` 视图，再用它构造 `PixelSource`。调用 `painter.draw_pixels(at, source)` 时，黑色像素也会覆盖画布。给字形着色时，你可以用 `painter.draw_pixels(at, source, ink, scale)`，只把非黑像素画成指定颜色的方块，按整数倍放大。绘制期间请保持原始像素数据不变。`Image` 只复制 `PixelSource` 视图，你要保留底层像素数据，直到控件不再使用这份数据。
- 文本。UTF-8 解码住 `base`，`MonoFont` 视图组装字模组头文件（码点二分查表、共享位块、每字模自带 advance 与偏移），`TextLayout` 游标是间距规则唯一住处，`measure_text` 与 `draw_text` 同源，换行与缺字跳过都有判例。
- 渲染管线。绘制发生在场景坐标系的窗口里，缓冲形状由编译期光栅 profile（尺寸与像素格式一对）决定，屏幕尺寸只是运行期循环参数，整幅、水平条带与交换缓冲（`SwapCanvas` 双店换向，前台永远持有上一个完整轮）是同一模型的三种配置，三档格式下条带重画与整幅逐像素一致有判例（480×320 屏、64 行条带三档的字节预算写成 static_assert）。控件状态改变时当场申报欠画区域，`run_dirty` 一轮只重画被申报的条带，区域装不下时折叠成包围盒，保证不漏画。区域提交有整字节快路径：字节对齐时按字节搬，尾位掩码融合不殃及邻居，逐位路径留作正确性底线。
- 动画与帧循环。`examples/signal` 在宿主时钟上推进相位，`tick` 在绘制外写状态、只申报示波区欠画；HOLD 冻结时一轮零提交，固定相位快照与离屏自测让动画可复现。波形走定点正弦表与两像素 Bresenham，不碰浮点。
- 小游戏。`examples/snake` 是 480×320 的 `VISOR // SNAKE`：30×20 格子、固定步长、两格输入缓冲、食物与加速、暂停/重开/黑白反相；`--demo` 自动巡演，固定种子快照与离屏自测，规则对象不碰绘制。
- 取模工具 `tools/fontgen` 独立构建：子命令 `image` 把二进制 PBM（P4）图片转成与画布同款打包的 C++ 点阵数组头文件，子命令 `font` 把一张条带图按格子切成字模组头文件（码点连续标号，字距烤进格子），子命令 `bdf` 从 BDF 点阵字体（文泉驿、GNU Unifont 一类授权干净的自由字体）按码点范围切子集，比例字模自带 advance 与偏移，独立测试与命令行界面齐备。
- 第二站已开工的纯逻辑半边（2026-10-12 拍板 SSD1306、I2C、128x64）：bindings 按宿主分目录（离屏替身与 SSD1306 各立门户），画布行主序到 GDDRAM 页主序的转换在 PC 侧先行验证，I2C 传输与初始化时序等主控板定了再动工。Cinux 宿主的 visor 侧已落地：1bpp 与 RGB565 到 XRGB8888 的帧展开（核内单色或 565 时各自的方向）与 /dev/event0 事件翻译在 `bindings/cinux` 以 PC 判例先行验证，Cinux 链接层标准库白名单零违规（适配层在 CinuxOS 仓另批）。PC 窗口宿主线已收口（2026-10-14 拍板 X11 起步，2026-10-21 提交策略落地）：keysym 与指针词的事件翻译在 `bindings/x11` 以 PC 判例先行验证，`X11WindowHost`（开窗、影子帧、暴露重放、宿主表三口接 Xlib）与演示二进制 `examples/x11_window` 已落地，区域提交走 `SubmitPlan`：入区先裁剪到窗口、贴边或重叠合并、满容坍缩成包围盒，一轮的区域攒成一批在下轮 poll 一次送出，无头判例跑 Xvfb 读回差分，真窗口直接弹在桌面显示上（WSLg 下 `DISPLAY=:0 ./build/examples/x11_window`）。两个窗口宿主都带状态面：协议错误记进宿主自己的错误计数和最后错误码，断连记进状态，上层每轮查得到，进程不再被 Xlib 的默认处理拽下去。

正在路上的：更多控件与布局、真实 OLED 与 SPI 彩屏开发板（SPI 宿主的纯逻辑半边与探针判据先行，真板探针等硬件，驱动适配另线推进）、Cinux 宿主（visor 侧已落地，适配层在 CinuxOS 仓推进）。路线与每一步的待办见[待办清单](document/todo/README.md)。

## 构建与验证

无论你选哪个配置档，构建 visor 都需要 aex。我们把子模块固定在 `v0.1.0`（`7068409`）。第一次配置前，在 visor 仓库根目录运行下面的命令，只取 aex，不递归下载它的旧示例依赖：

```bash
git submodule update --init -- third_party/base/aex
```

在 Linux 上按默认配置构建时，你需要支持 C++23 的编译器、CMake 3.28 以上、Python 3.11 以上、Ninja 和 pkg-config。请安装 X11 开发库、`wayland-client` 1.26 以上、`wayland-protocols` 和 `wayland-scanner`。如果只想编译框架，不想安装窗口系统的开发库，你可以直接选下文的 `core-only` 档。

要运行默认测试，你还需要 Xvfb、Weston 和支持 C++23 的 ARM Linux 交叉编译器。请确认 `XDG_RUNTIME_DIR` 指向当前用户可写的目录，Weston 要在其中创建套接字。交叉编译测试依次查找 `/opt/arm-gnu-toolchain/bin/arm-none-linux-gnueabihf-g++`、`PATH` 中的 `arm-linux-gnueabihf-g++` 和 `aarch64-linux-gnu-g++`，三者都没有时测试会失败。

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_COMPILER=g++
cmake --build build
ctest --test-dir build --output-on-failure
```

测试全部通过时，你会在 CTest 的汇总里看到 `100% tests passed`。如果还要检查格式、运行静态分析或生成 API 文档，请分别安装 clang-format、clang-tidy 或 Doxygen。普通构建和测试不需要这三个工具。

默认构建完成后，你可以在仓库根目录运行 `primitives_gallery`，无需开窗就能生成一张 PPM 图片，对比同一份像素按原尺寸、居中、等比缩放和裁剪显示的效果。省略输出路径时，程序在当前目录生成 `primitives_gallery.ppm`。

```bash
./build/examples/primitives_gallery build/primitives_gallery.ppm
```

默认档还提供 `desktop_controls`。你可以用 `--menu` 和 `--dialog` 分别保存菜单和确认框的快照。`--self-test` 运行离屏自测，成功时会显示 `desktop_controls self-test: ok`。在 Linux 默认配置下，`--window` 需要可用的 X11 显示。

```bash
./build/examples/desktop_controls --menu build/menu.ppm
./build/examples/desktop_controls --dialog build/dialog.ppm
./build/examples/desktop_controls --self-test
./build/examples/desktop_controls --window
```

在窗口里，你可以右击树或列表中的一行，从菜单选择 `RESET VIEW...`，在弹出的对话框中确认后，选中行和滚动位置就会重置。窗口只操作示例数据，不会读写路径指向的文件。

路径栏只接受可打印的 ASCII 字符，最多容纳 64 字节。你可以按 Enter 提交，按 Esc 恢复上次提交的路径，首次提交前则恢复初始路径。如果你在满 64 字节后继续输入，路径栏会拒绝多出的字符并禁止提交。用 Backspace 删除一个字符或按 Esc 恢复路径后，就能再次提交。

### 构建配置

你可以用 TOML 选择要构建的宿主和功能。配置按以下顺序合并，后者覆盖前者：

- `config/base.toml` 放每个键的默认值。
- `config/profiles/<名字>.toml` 由 `-DVISOR_PROFILE=<名字>` 选中，只写和默认不同的键。
- `visor.local.toml` 是个人覆盖，住仓根，已 gitignore，样板见 `config/visor.local.example.toml`。

你可以在 `config/schema.toml` 里查到支持的宿主和功能。`tools/build-config/config_ladder.py` 用 Python 标准库读取、校验并合并配置，不需要安装第三方包。

默认档启用 X11、Wayland、测试和示例。你可以用 `core-only` 档关掉这四项：

```bash
cmake -S . -B build-core -G Ninja -DVISOR_PROFILE=core-only
cmake --build build-core
```

在 PC 和 MCU 上，你的应用都链接同一个 CMake 目标 `visor.ui`，无需选择内存模式。CMake 会一并链接静态库 `visor.host`，它为 aex 提供默认的内存分配和释放函数。

要让 aex 把板上的内存池当作堆，你只需在最终应用的源文件里定义 `aex::host::Allocate` 和 `aex::host::Deallocate`。链接时就会选用这两个函数，不需要配置开关或运行时注册。标准库和 FreeType 的内部分配不会自动改用 aex，运行库用哪块内存作堆由板端决定。

你可以参考 [Cortex-M4 堆分配测试](tests/mcu/heap.cpp)。测试让 newlib 和 aex 共用一个 16 KiB 内存池，检查进入 `main` 前能否创建 `Label`，池满时更新失败是否保留原有文本和边界，以及归还内存后能否重试并重绘。

如果你要在 QEMU 中运行这项 Cortex-M4 堆分配测试，除了 CMake 3.28 以上、Ninja 和 Python 3.11 以上，还需要 `qemu-system-arm`、`timeout` 和 Arm GNU 裸机工具链。请确认工具链包含 C++23 标准库、newlib 和用于半主机通信的 `rdimon.specs`。

在仓库根目录运行下面的脚本时，CMake 使用 `core-only` 档，只交叉构建 `visor.ui` 及其依赖。脚本随后单独编译并链接测试程序，交给 QEMU 运行。测试成功时，你会看到 `M4: startup, pool exhaustion, repaint and reuse passed.`

```bash
bash scripts/checks/mcu_heap.sh
```

如果你需要在运行时解码 PNG，请在 aex 之外再初始化 zlib 和 libpng，然后选 `pc-image` 档。自测成功时，你会看到 `png roundtrip self-test: ok`：

```bash
git submodule update --init -- third_party/base/zlib third_party/image/libpng
cmake -S . -B build-image -G Ninja -DVISOR_PROFILE=pc-image
cmake --build build-image --target png_roundtrip
./build-image/examples/png_roundtrip --self-test
```

配置时，你可以从 CMake 输出核对合并结果和八位指纹。生成的 `build_config.hpp` 也记录了指纹。配置里出现未登记的键时，`config_ladder.py` 会报错。验收脚本与 CI 用 `-DVISOR_LOCAL_CONFIG=OFF` 排除个人覆盖。

每批收尾时，我们用 `--full` 跑完九道检查和测试，任何一步失败就停。你需要先装好 clang-format 和 clang-tidy。要单独运行某项检查，请看[手动运行单项检查的命令](scripts/checks/README.md#单项手动跑)。

```bash
VISOR_CHECK_JOBS=4 scripts/checks/acceptance.sh --full
```

如果你省略 `--full`，脚本会构建并执行检查，但不运行测试程序。向 `main` 推送或提交 PR 会触发 [CI 的快速检查](.github/workflows/visor-check.yml)。

## 桌面字体

无论是否启用 FreeType，你都可以使用同一套 `visor::ui` 字体和 `Label` 接口。默认构建不包含轮廓字体文件加载功能。

要启用文件加载并运行桌面字体测试，请安装 FreeType 开发库，然后在仓库根目录执行以下命令。测试通过时，CTest 会报告 `100% tests passed`。

```bash
cmake -S . -B build-fonts -G Ninja -DVISOR_PROFILE=pc-fonts -DVISOR_LOCAL_CONFIG=OFF
cmake --build build-fonts --target visor.desktop_font_tests
ctest --test-dir build-fonts --output-on-failure -R '^visor\.desktop_font_tests$'
```

如果你使用其他配置档，可以在个人覆盖的 `[features]` 中设置 `desktop_fonts = true`。上面的测试命令使用 `pc-fonts`，并明确关闭了个人覆盖。

用 `visor::ui::FontDatabase::supports_file_loading()` 可以查询当前构建是否编入了文件加载后端。即使返回 `true`，后端也可能在运行时初始化失败。

应用调用 `FontDatabase::add_file` 时，传入 UTF-8 路径（`std::string_view`），再检查返回的 `std::expected<std::string, FontLoadError>`。成功时可以取出注册的字族名，失败时可以读到错误原因。未编入 FreeType 后端时，错误为 `FontLoadError::Unsupported`。

下面用仓库自带的测试字体构造一个中英混排标签。示例路径相对于仓库根目录。`Label` 先按请求的字族与字重匹配轮廓字体。如果选中的字体缺少某个字符的字形，排版会按 `set_fallback_families` 给定的顺序查找后备字族。这里 `UI` 提供 `A`，`UI CJK` 提供「中文」。

```cpp
#include <array>
#include <string_view>

#include "visor/ui/font/font.hpp"
#include "visor/ui/widgets/label/label.hpp"

int main() {
    visor::ui::FontDatabase fonts;
    auto latin = fonts.add_file("tests/desktop/fixtures/visor-test-latin.ttf", "UI");
    auto chinese = fonts.add_file("tests/desktop/fixtures/visor-test-cjk.otf", "UI CJK");
    if (!latin || !chinese) {
        return 1;
    }

    fonts.set_default_family("UI");
    constexpr std::array fallbacks{std::string_view{"UI CJK"}};
    fonts.set_fallback_families(fallbacks);
    visor::ui::Label title{fonts, {12, 8}, "A 中文 A", {.family = "UI", .pixel_size = 20}};
    return title.valid() ? 0 : 1;
}
```

如果要直接排版，可以包含 `visor/ui/layout/text_layout.hpp`，使用 `visor::ui::TextLayout`。轮廓字体排版支持中英横排、显式换行和设备缩放。绘制时，visor 在 XRGB8888 和 RGB565 画布上按字形覆盖率混合颜色。应用需要自行注册轮廓字体文件，系统字库发现和复杂塑形留待后续。

应用也可以用生成的 `visor::draw::MonoFont` 构造数据库，例如 `visor::ui::FontDatabase fonts{bitmap_font}`。只有数据库尚未注册任何轮廓字体时，布局才会用该点阵字体按原始尺寸（1×）排版整段文本。轮廓字体缺少个别字形时，布局仍按后备字族查找。

数据库借用 `bitmap_font` 对象，因此应用必须保留该对象及其引用的字体数据，直到最后一个使用它的布局销毁。应用也必须让数据库比引用它的 `Label` 活得更久。如果应用直接使用 `TextLayout` 排版点阵文本，还要保留布局借用的文本，直到布局销毁。

`Label` 默认复制文本。构造后，你可以用 `valid()` 检查标签是否有效。如果 aex 无法为新文本分配缓冲区，`set_text()` 会返回 `false`，原有文本和边界保持不变。直接传入 `MonoFont` 构造标签时，标签复制字体视图，借用文本。你需要保留文本、字形表、位图数组和后备字体链，直到标签不再使用它们。

## Windows 控件演示

请先按[构建与验证](#构建与验证)中的第一条命令初始化 aex。你可以用 `windows` 档只启用 Win32 窗口，不需要 X11、Wayland 或图像子模块。MSVC 与 MinGW 使用不同的构建目录。CMake 按编译器载入 [MSVC](cmake/compilers/MSVC.cmake) 或 [GNU 风格](cmake/compilers/GNUStyle.cmake) 的参数。Windows 配置档仍然用 TOML，不需要 CMake Presets。

用 MSVC 时，从 Visual Studio Installer 安装「使用 C++ 的桌面开发」工作负载。确认 CMake 3.28 以上和 Python 3.11 以上可用，在 **x64 Native Tools Command Prompt for VS** 里执行：

```bat
cmake -S . -B build-msvc -G "NMake Makefiles" -DCMAKE_BUILD_TYPE=Release -DVISOR_PROFILE=windows -DVISOR_LOCAL_CONFIG=OFF
cmake --build build-msvc
ctest --test-dir build-msvc --output-on-failure
build-msvc\examples\win32_window.exe
```

`VISOR_SANITIZE`（ASan 和 UBSan）和 `VISOR_TSAN` 是 GNU 风格工具链的构建选项，MSVC 会在配置时明确拒绝。

用 MinGW 时，在 MSYS2 的 UCRT64 终端执行：

```bash
pacman -S --needed mingw-w64-ucrt-x86_64-{gcc,cmake,ninja,python}
cmake -S . -B build-win32 -G Ninja -DVISOR_PROFILE=windows -DVISOR_LOCAL_CONFIG=OFF
cmake --build build-win32
./build-win32/examples/win32_window.exe
```

演示和 X11 版共用同一套控件。可以用鼠标点按钮、拖动滑块，用 Tab 切焦点，再用方向键调整选项。`--color` 切到彩色画布，`--strip` 改用条带画布，两者可以一起用。窗口大小改变时会缩放同一张画布，不重新排版。宿主冒烟测试用 `ctest --test-dir build-win32 --output-on-failure` 运行，需要可用的 Windows 桌面。

## 黑白控件演示

```bash
DISPLAY=:0 ./build/examples/x11_window
./build/examples/x11_window --snapshot /tmp/visor-controls.pbm
```

桌面示例使用 480×320 的单色画布、两倍显示，包含可编辑文本、复选框、滑块、单选组、下拉框，以及带文字的实心／描边按钮。纸白与夜黑主题即时切换，Tab 遍历焦点，方向键调整滑块与选项。示例字模随源码提供，不需要系统字体；嵌入式仍可自行选择画布尺寸。样式与裁剪的实现见[第二十八章](document/tutorials/28-control-polish.md)。

## 字体演示

请先按[桌面字体](#桌面字体)中的步骤安装 FreeType 开发库，用 `pc-fonts` 档配置 `build-fonts`。这个示例需要启用桌面字体、X11 和离屏宿主。你可以在仓库根目录用自带的测试字体运行自测。生成快照前，请把命令中的 `/path/to/font.ttf` 换成你自己的字体文件路径。字体需要包含 `Application default font` 和 `Visor 2.0 点阵与轮廓` 里的所有字符。最后一条命令需要可用的 X11 显示。

```bash
cmake --build build-fonts --target font_demo
./build-fonts/examples/font_demo --self-test tests/desktop/fixtures/visor-test-latin.ttf
./build-fonts/examples/font_demo --snapshot build-fonts/font-demo.pbm "/path/to/font.ttf"
./build-fonts/examples/font_demo
```

自测成功时，你会看到 `font demo self-test: ok`。不带字体文件运行自测时，程序只检查文本测量和点阵回退。传入文件后，`Application::add_font_file` 注册轮廓字体，程序还会检查跟随默认字体的标签是否重新测量。CTest 中对应的测试名是 `visor.font_demo.selftest`。

你可以对比快照和窗口中的三行文字。页眉、页脚和第一行始终用内置点阵字体。下面两行跟随 `Application` 的默认字体，在快照中使用你提供的轮廓字体，在不带参数打开的窗口中使用内置点阵字体。

## 单色信号台演示

```bash
DISPLAY=:0 ./build/examples/signal
./build/examples/signal --snapshot build/visor-signal.pbm --at-ms 1200
./build/examples/signal --self-test
```

`examples/signal` 是一台会动的 480×320 单色信号台：左边 304×180 示波区在点状网格上画实时波形，右边 XY / YT / SPEC 三种模式与频率、幅度、相位、余辉读数，下面四个旋钮加 RUN/HOLD、INVERT 两个按钮。点按盘面或绕圈转动旋钮，指针跟手实时改变李萨如结、扫描波形或频谱柱；HOLD 冻结相位，INVERT 在夜黑与纸白之间整屏反相。`--demo` 自动巡演，`--paper` 选纸白，`--at-ms` 固定相位出快照，`--self-test` 在离屏宿主上验证条带重放、脏区账本与旋钮转向，不需要显示服务。实现与判例见[第二十九章](document/tutorials/29-signal-loop.md)。

## 单色贪吃蛇

```bash
DISPLAY=:0 ./build/examples/snake
./build/examples/snake --snapshot build/visor-snake.pbm --demo --at-ms 30000
./build/examples/snake --self-test
```

`examples/snake` 是 480×320 的 `VISOR // SNAKE`：30×20 的格子，蛇每 160 毫秒走一步，吃食物变长、提速，方向键转向，Space 暂停／继续，Enter 重开，I 在夜黑与纸白之间反相。棋盘每两格有一个格点，空着的棋盘也读得出尺度；页眉是分数、长度与速度。`--demo` 让贪心 AI 自动巡演，死了自动重开；`--seed` 换一局食物序列，`--paper` 选纸白，`--at-ms` 固定节拍出快照，`--self-test` 在离屏宿主上验证规则、固定步长、两格转向缓冲与棋盘脏区，不需要显示服务。实现与判例见[第三十章](document/tutorials/30-snake.md)。

## 文档地图

- [跟跑教程](document/tutorials/01-skeleton.md)：从空仓库到动画信号台、贪吃蛇与颜色三层拆分的三十一章正文，入口导读与逐批推进记录在[教程目录](document/tutorials/README.md)。
- [待办清单](document/todo/README.md)：按验收梯队分站的路线图，含分叉前置条件与留档决定。
- [验收脚本 README](scripts/checks/README.md)：九道检查各自覆盖什么。

API 文档不入库，`visor.docs` 目标生成到 `build/api/`。
