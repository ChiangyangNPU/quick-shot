# QuickShot 屏幕取色功能技术文档

## 1. 概述

QuickShot 的屏幕取色（Color Picker）功能提供两种取色方式：**独立快捷键取色**（全局热键触发，不进入截图流程）与**截图选区取色**（截图选区吸附/绘制阶段放大镜自动跟随）。取色结果支持 HEX / RGB / HSL 三种格式循环切换并复制到剪贴板，格式选择全局记忆。

整个取色功能为纯 C++/Qt 实现，不依赖任何第三方库；像素来源为**冻结快照**（触发时一次性抓屏），放大镜渲染、采样、格式化全部本地完成。

### 1.1 核心特性

- **两种取色模式**：独立快捷键（`Alt+C`，可配置）随时取色；截图选区吸附/拖拽阶段放大镜自动跟随
- **放大镜跟随**：最近邻放大（15 列 × 10 行源像素，12x），中心取色像素高亮框，像素网格辅助辨认
- **三种颜色格式**：HEX（`#RRGGBB`）/ RGB（`rgb(255, 87, 51)`）/ HSL（`hsl(11, 100%, 60%)`），滚轮/Tab 循环切换，格式全局持久化
- **实时坐标显示**：信息条显示光标全局屏幕坐标
- **操作提示内嵌**：信息条按模式显示对应操作提示与 Esc 提示，随界面语言切换
- **多显示器支持**：macOS 跨屏自动重抓所在屏；Windows 一次抓取整个虚拟桌面
- **无第三方依赖**：仅依赖 Qt

### 1.2 交互总览

| 操作 | 独立取色器（`Alt+C`） | 截图选区取色（`Alt+Q` 后） |
|---|---|---|
| 触发 | 全局热键 / 托盘菜单「取色」 | 进入截图后选区吸附/拖拽阶段自动出现 |
| 移动取样 | 鼠标移动，放大镜跟随光标 | 同左（像素来自截图冻结背景） |
| 切换格式 | `滚轮` 或 `Tab` | `Shift+滚轮`（普通滚轮留给吸附层级切换） |
| 复制颜色 | `左键单击` 或 `C` | `C`（光标处显示「已复制」提示） |
| 退出 | `Esc` / `右键` / 再次按 `Alt+C`（开关行为） | 选区进入 `Captured` 状态后放大镜自动隐藏 |

---

## 2. 整体架构

### 2.1 架构图

```mermaid
graph TB
    subgraph 入口层
        A[全局热键 Alt+C / 托盘菜单]
        B[SnipScreen 截图流程]
    end

    subgraph 取色核心层
        C[ColorPickerOverlay 独立取色覆盖窗口]
        D[ColorLoupe 取色放大镜控件]
    end

    subgraph 宿主层
        E[Selector 选区组件]
    end

    subgraph 支撑层
        F[ConfigManager 配置]
        G[TranslationManager 翻译]
        H[Utils / QScreen 抓屏]
        I[QGuiApplication 剪贴板]
    end

    A -->|dispatchShortcutAction| C
    B -->|setColorSource 冻结背景| E
    E -->|内嵌子控件| D
    C -->|内嵌子控件| D

    D -->|读格式/写格式| F
    C -->|读提示文案| G
    E -->|读提示文案| G
    C -->|启动时抓屏| H
    D -->|采样 m_source 图像| H
    C -->|复制颜色| I

    style C fill:#e1f5fe
    style D fill:#fff3e0
    style E fill:#e1f5fe
```

### 2.2 模块职责

| 模块 | 文件 | 职责 |
|---|---|---|
| `ColorPickerOverlay` | `src/capture/ColorPickerOverlay.{h,cpp}` | 独立取色覆盖窗口：抓取冻结快照并显示全屏透明覆盖层；处理左键复制/右键与 Esc 退出/滚轮与 Tab 切换格式；macOS 跨屏检测（30ms 定时器）；提供 `showCopiedToast()` 供两种模式共用的「已复制」提示 |
| `ColorLoupe` | `src/capture/ColorLoupe.{h,cpp}` | 取色放大镜控件（两种模式共用）：采样、最近邻放大渲染、像素网格、中心高亮框、坐标显示、颜色格式化与格式持久化 |
| `Selector` 集成 | `src/capture/Selector.{h,cpp}` | 选区吸附/绘制阶段显示放大镜、`C` 复制、`Shift+滚轮` 切换格式；发 `colorCopied` 信号 |
| `SnipScreen` 集成 | `src/capture/SnipScreen.{h,cpp}` | `startColorPicker()` 入口；`updateSelectorColorSource()` 受 `colorPicker/enabled` 开关控制；连接 `colorCopied` 显示提示 |

---

## 3. 交互设计

### 3.1 独立取色器（Alt+C）

1. 按下全局热键（默认 `Alt+C`）或点击托盘菜单「取色」。
2. 程序**先抓取屏幕冻结快照，再显示覆盖窗口**——放大镜像素来自快照，覆盖窗口自身不会出现在快照里。
3. 覆盖窗口（所在屏/虚拟桌面大小，除放大镜外完全透明）模态接收鼠标与键盘，放大镜跟随光标。
4. 单击（或 `C`）复制当前格式颜色 → 光标处显示「已复制 #XXXXXX」提示 → 关闭；`Esc` / `右键` 取消退出。
5. 再次按下 `Alt+C` 关闭已打开的取色器（开关行为）；截图/录屏会话进行中按 `Alt+C` 被忽略（选区内已有取色放大镜）。

### 3.2 截图选区取色

- 选区处于 **PreySelecting（吸附）/ FreeSelecting（拖拽）** 状态时，放大镜自动跟随光标，像素来自 `SnipScreen` 的冻结背景（`m_background`）。
- 进入 `Captured` 状态（选区完成）后放大镜自动隐藏；右键重新进入吸附阶段时再次出现。
- `C` 复制当前颜色（仅选区阶段有效；标注模式/文本编辑时为 `Locked` 状态，不会误触发）。
- 取色源由 `SnipScreen::updateSelectorColorSource()` 在抓取背景后与 macOS 跨屏重抓后传入；设置开关关闭时传空源（放大镜不显示）。

### 3.3 颜色格式

| 格式 | 输出示例 | 说明 |
|---|---|---|
| HEX | `#FF5733` | 大写 RRGGBB，最常用 |
| RGB | `rgb(255, 87, 51)` | 十进制分量 |
| HSL | `hsl(11, 100%, 60%)` | 色相 0-359，饱和度/亮度百分比；无彩色色相约定为 0 |

格式循环顺序为 HEX → RGB → HSL → HEX，独立取色器与截图选区共用一份配置，切换即持久化。

---

## 4. 关键实现

### 4.1 冻结快照抓屏

独立取色器的像素来源为触发时一次性抓取的冻结快照（`grabColorPickerSnapshot`，`ColorPickerOverlay.cpp` 内部静态函数）：

| 平台 | 抓取方式 | 几何 |
|---|---|---|
| macOS | `screenAt(QCursor::pos())->grabWindow(0)` + `setDevicePixelRatio(dpr)` | 鼠标所在屏；用背景逻辑尺寸修正 `QScreen::geometry()` 不含菜单栏的问题（与 `SnipScreen::grabVirtualDesktop` 同一约定） |
| Windows | `Utils::grabVirtualDesktopPixmap()`（Win32 BitBlt，物理像素 dpr=1） | `DisplayInfo::virtualScreenGeometry()` 虚拟桌面并集 |
| 其他 | 主屏 `grabWindow(0)` | 主屏 geometry |

- **先抓后显**：快照在覆盖窗口 `show()` 之前抓取，窗口自身不会进入快照。
- **macOS 跨屏**：30ms 定时器（仿 `SnipScreen::checkScreenSwitch`）检测光标跨屏，**先抓新屏快照、再移动窗口**，同样避免把自身抓进快照。
- 快照以 `QImage` 缓存于 `ColorLoupe`（`setColorSource` 时 `toImage()` 一次），逐帧采样零抓屏开销。

### 4.2 坐标映射

全局禁用 Qt HiDPI 缩放（`main.cpp` 设置 `QT_ENABLE_HIGHDPI_SCALING=0`），全局坐标即物理像素（Windows）或逻辑点（macOS）。取色像素映射与 `SnipScreen::grabVirtualDesktop` 约定一致：

```
imagePos = (cursorGlobal − sourceGeometry.topLeft()) × dpr
```

`sourceGeometry` 为快照覆盖的全局几何（macOS 含菜单栏向上修正），`dpr` 为快照的 devicePixelRatio。光标超出快照范围时放大镜隐藏。

### 4.3 放大区渲染

- **最近邻放大**：`drawImage` 关闭 `SmoothPixmapTransform`，源像素块边界清晰（15 列 × 10 行 × 12px = 180 × 120）。
- **像素网格**：每格边界绘制淡白色 1px 细分线（alpha 36）。
- **中心高亮框**：白色 2px 外框 + 深色 1px 内框标记取色像素（深浅色内容都可见）。`kSrcRows` 为偶数，取色像素位于几何中心偏下半格，以高亮框为准；`kSrcCols` 为奇数，水平方向居中。
- **圆角裁剪**：放大内容 `setClipPath` 裁剪到圆角矩形（半径 8）内，描边与卡片元素不覆盖任何可见放大像素（历史上曾因边框压在内容最外圈导致"左右下边缘错色"，见 8.2）。
- **信息条**：放大区下方独立圆角矩形（间隙 6px），四行：色块+颜色值、光标坐标、操作提示（按模式不同）、Esc 提示；白色外圈沿两个元素圆角勾边。

### 4.4 越界裁剪与比例映射

光标贴近屏幕边缘时 `srcRect` 会超出源图像边界。Qt 的 `drawImage` 会把裁剪后的源**拉伸到整个目标区**（错色），因此按比例映射到目标子矩形：

```cpp
const QRect srcClipped = srcRect.intersected(m_source.rect());
const qreal scaleX = qreal(content.width()) / srcRect.width();
const qreal scaleY = qreal(content.height()) / srcRect.height();
const QRectF dst(content.left() + (srcClipped.left() - srcRect.left()) * scaleX,
                 content.top()  + (srcClipped.top()  - srcRect.top())  * scaleY,
                 srcClipped.width()  * scaleX,
                 srcClipped.height() * scaleY);
painter.drawImage(dst, m_source, srcClipped);
```

越界区域保持深色卡片底色，不做兜底填充。

### 4.5 颜色格式化与持久化

- `ColorFormat` 枚举（`Hex`/`Rgb`/`Hsl`）与配置字符串互转（`colorFormatToString` / `colorFormatFromString`）定义在 `ColorLoupe.h`。
- `colorToString(color, format)` 按格式输出字符串；HEX 用 `asprintf("#%02X%02X%02X")` 保证大写；HSL 用 `hslHue()/hslSaturationF()/lightnessF()`，无彩色色相定为 0。
- 格式持久化：`ConfigManager` 键 `colorPicker/format`，在 `ColorLoupe::cycleFormat()` 中写入并 `sync()`；构造时读回。

### 4.6 复制与提示

- 复制：`QGuiApplication::clipboard()->setText(colorString)`（与 OCR/翻译复制同风格）。
- 「已复制 %1」提示：`ColorPickerOverlay::showCopiedToast()` 静态方法，独立顶层无边框窗口（模式仿 `SnipScreen::onSwitchMode` 的提示窗），约 1.2s 自动消失，定位在光标右上并钳制到所在屏内；独立取色器与截图选区两条路径共用。

---

## 5. 配置项

| 配置键 | 默认值 | 说明 |
|---|---|---|
| `colorPicker/enabled` | `true` | 截图选区时是否显示取色放大镜（独立取色器不受此开关控制） |
| `colorPicker/format` | `hex` | 复制格式 `hex` / `rgb` / `hsl`，滚轮/Tab 切换时自动写入 |

- 默认值注册于 `ConfigManager::scalarDefaults()`。
- `colorPicker/enabled` 在「设置 → 通用」有开关（`SettingsGeneralTab`，即时写配置，下次截图生效）。

---

## 6. 快捷键

独立取色器热键由快捷键数据表驱动（`kShortcutConfigs`，`ShortcutType::ColorPicker`，默认 `Alt+C`），托盘菜单项、设置页快捷键行、默认值写入自动生效，详见 [快捷键说明](shortcuts.md)。选区内交互键（`C` / `Shift+滚轮`）为固定约定。

## 7. 国际化

新增键（6 种语言均含）：`tray.colorpicker`、`shortcut.colorpicker.label`、`colorPicker.magnifier`（设置开关）、`colorPicker.copied`（"已复制 %1"）、`colorPicker.hint.picker` / `colorPicker.hint.selection`（操作提示）、`colorPicker.hint.esc.picker` / `colorPicker.hint.esc.selection`（Esc 提示）。托盘菜单与提示文字中的快捷键以平台原生格式显示（macOS `⌥/⇧`，Windows `Alt+`），与设置页一致。

---

## 8. 平台差异与测试

### 8.1 平台差异

| 事项 | macOS | Windows | Linux |
|---|---|---|---|
| 覆盖范围 | 单屏窗口模式（光标所在屏），跨屏自动跟随重抓 | 整个虚拟桌面（一次快照） | 主屏 |
| 抓屏 | `QScreen::grabWindow(0)` + 菜单栏几何修正 + DPR | Win32 BitBlt（dpr=1） | `grabWindow(0)` |
| 窗口标志 | `Tool|Frameless|StaysOnTop`（不用 BypassWindowManagerHint，兼容 Sidecar/AirPlay；显示后抬到菜单栏之上） | 同左 + `BypassWindowManagerHint` | 同 Windows |
| 抓屏权限 | 需屏幕录制授权（与截图共用） | 无需 | 视桌面环境 |

### 8.2 测试

- `tests/ColorLoupeRenderTest.cpp`：离屏渲染回归——纯白源图逐像素断言可见放大像素不被描边/信息条覆盖、白色外圈四边完整、源矩形越界时按比例映射（右下子区域 + 卡片底色兜底）。
- 快捷键表扩容由 `GlobalShortcutKeyMapTest` 覆盖注册链路。

### 8.3 历史坑位（避免回归）

- **边框压进放大像素**：早期版本边框描边画在 `loupeRect` 上，且上边线落在控件外被裁掉，表现为"左/右/下边缘发暗、顶部正常"。现布局中放大内容严格画在内容矩形内，任何描边不与其重叠。
- **源越界拉伸**：`drawImage` 对越界源矩形会拉伸填满目标区（假色），必须按 4.4 的比例映射处理。
- **快捷键歧义**：同窗口两个相同键的 `QShortcut` 会互相歧义（都失效）——选区内格式切换因此使用 `Shift+滚轮` 而非 `Tab`（`Tab` 被标注"循环换色"占用）；独立取色器是独立顶层窗口，`Tab` 无冲突可用。

---

## 9. 已知约束

- **快照为触发时冻结**：独立取色器打开期间屏幕内容变化（如视频播放）不会反映在放大镜里；取静态 UI 颜色的主场景不受影响，实时采样留作后续增强。
- **macOS 副屏透明窗口**：Sidecar/AirPlay 副屏对跨屏透明窗口支持不佳（与截图覆盖层同一限制），取色覆盖窗口采用单屏窗口模式规避。
- **取色像素行数为偶数**：几何中心偏下半格（见 4.3），如需完全居中需将 `kSrcRows` 改为奇数并相应调整放大区高度。
