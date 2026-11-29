# 快捷键说明

QuickShot 的快捷键系统分为四大类，与「设置 → 快捷键」选项卡的分组一一对应：

| 分类 | 是否可配置 | 适用场景 | 实现方式 |
|---|---|---|---|
| [全局热键](#一全局热键可配置) | ✅ 可在「设置 → 快捷键」自定义 | 任意时刻系统级触发（无需激活窗口） | 系统级 API（Windows: `RegisterHotKey`，macOS: Carbon `RegisterEventHotKey`） |
| [标注工具](#二标注工具固定) | ❌ 固定约定，不进设置 | 截图/录屏选区完成或 PinWindow 标注模式下切换工具 | `QShortcut`（由 `AnnotationShortcutController` 统一管理） |
| [标注操作](#三标注操作固定) | ❌ 固定约定，不进设置 | 截图/录屏选区完成或 PinWindow 标注模式下编辑标注 | `QShortcut`（由 `AnnotationShortcutController` 统一管理） |
| [贴图快捷键](#四贴图快捷键固定) | ❌ 固定约定，不进设置 | 贴图窗口（PinWindow）激活时操作 | `QShortcut`（标注模式下由 `AnnotationShortcutController` 管理）/ `keyPressEvent`（非标注模式） |

> **设计原则**（与 Snipaste / ShareX 等主流软件一致）：**全局热键可配置，应用内编辑快捷键作为固定约定不进设置**，保持设置界面整洁、降低用户认知负担。

---

## 一、全局热键（可配置）

全局热键在任意时刻均可触发，无需激活 QuickShot 窗口。所有热键均可在「设置 → 快捷键」选项卡中自定义，修改后点击「确定」即时生效。

### 1.1 默认热键一览

| 功能 | 默认快捷键 | 配置项 | ShortcutType | 说明 |
|---|---|---|---|---|
| 截图 | `Alt+Q` | `shortcut_snip` | `Snip` | 进入区域截图模式 |
| 录屏 | `Alt+S` | `shortcut_record` | `Record` | 进入区域录屏模式 |
| 历史记录 | `Alt+H` | `shortcut_history` | `History` | 打开历史记录窗口 |
| 贴图（剪贴板） | `Alt+P` | `shortcut_pin` | `Pin` | 按时间倒序循环贴出历史截图：首次按下以鼠标当前位置为中心贴出最新截图（并夹在鼠标所在屏幕内），后续按下依次贴出更早记录（位置偏移 (24,24)，夹到屏幕边界内），到达最旧后循环回最新 |
| 全屏截图 | `Alt+Shift+F` | `shortcut_fullscreen` | `Fullscreen` | 截取整个虚拟桌面（多屏拼接），直接复制到剪贴板 |
| 活动窗口截图 | `Alt+Shift+W` | `shortcut_activewindow` | `ActiveWindow` | 截取当前前台窗口（含标题栏与边框），直接复制到剪贴板（仅 Windows 有效，其他平台返回空图） |
| 录屏暂停/恢复 | `Alt+Shift+S` | `shortcut_recordpause` | `RecordPause` | 录制中暂停 / 恢复（非录制状态无效） |
| 录屏停止 | `Alt+Shift+Q` | `shortcut_recordstop` | `RecordStop` | 停止录屏并保留视频文件（非录制状态无效） |
| 隐藏/显示所有贴图 | `Alt+Shift+P` | `shortcut_togglepins` | `TogglePins` | 一键隐藏所有 PinWindow，再次按下恢复显示 |
| 取色 | `Alt+C` | `shortcut_colorpicker` | `ColorPicker` | 启动独立屏幕取色器：放大镜跟随光标显示像素颜色与坐标，单击复制（滚轮/Tab 切换 HEX/RGB/HSL），Esc/右键退出；再次按下关闭（详见 [屏幕取色功能技术文档](color-picker.md)） |

### 1.2 快捷键命名约定

- **`Alt+` 前缀**：基础截图/录屏操作，高频使用，单键组合便于盲按。
- **`Alt+C`**：屏幕取色（Color 首字母），与基础操作同层级的单键组合，避免与 `Alt+Q/S/P` 语义混淆。
- **`Alt+Shift+` 前缀**：进阶操作（全屏/活动窗口/录屏控制/贴图显隐），与基础操作形成「基础 + Shift = 控制」的语义分组。
  - `Alt+Shift+F/W` 用 Shift 避开浏览器 / Office 的 `Alt+F` / `Alt+W` 菜单激活冲突。
  - `Alt+Shift+S/Q` 与录屏 `Alt+S` / 截图 `Alt+Q` 形成「基础触发 + Shift 控制」的成对关系。
  - `Alt+Shift+P` 与贴图 `Alt+P` 形成「基础触发 + Shift 控制」的成对关系。

### 1.3 自定义方法

1. 打开「设置 → 快捷键」选项卡。
2. 在对应功能行的输入框中按下新的快捷键组合。
3. 点击「确定」保存并即时生效；点击「取消」放弃修改；点击「恢复」重置为默认值。

> ⚠️ `Fn + 字母` 组合不推荐使用，日常打字时易误触发截图或录屏。Windows 平台不适用 Fn 修饰问题（无需特殊处理）；macOS 采用 Carbon `RegisterEventHotKey` 方案后，Fn 不支持作为修饰键注册全局热键（`setFnKeyCallback` 仅保留兼容、调用时写警告日志，见 [7.9 跨平台支持](#79-跨平台支持)）。

### 1.4 数据驱动配置表

全局热键通过 `ShortcutTypes.h` 中的 `kShortcutConfigs[]` 数据表统一定义，新增/删除快捷键只需修改此表即可，其他代码自动生效：

```cpp
static const ShortcutConfigItem kShortcutConfigs[] = {
    { ShortcutType::Snip,         "shortcut_snip",         "Alt+Q",        "trayCapture",      "Capture",                "shortcut.snip.label",         "Snip" },
    { ShortcutType::Record,       "shortcut_record",       "Alt+S",        "trayRecord",       "Record",                 "shortcut.record.label",       "Record" },
    { ShortcutType::History,      "shortcut_history",      "Alt+H",        "tray.history",     "History",                "shortcut.history.label",      "History" },
    { ShortcutType::Pin,          "shortcut_pin",          "Alt+P",        "tray.pin",         "Pin Clipboard",          "shortcut.pin.label",          "Pin Clipboard" },
    { ShortcutType::Fullscreen,   "shortcut_fullscreen",   "Alt+Shift+F",  "tray.fullscreen",  "Fullscreen Capture",     "shortcut.fullscreen.label",   "Fullscreen Capture" },
    { ShortcutType::ActiveWindow, "shortcut_activewindow", "Alt+Shift+W",  "tray.activewindow","Active Window Capture",  "shortcut.activewindow.label", "Active Window Capture" },
    { ShortcutType::RecordPause,  "shortcut_recordpause",  "Alt+Shift+S",  "tray.recordpause", "Record Pause/Resume",    "shortcut.recordpause.label",  "Record Pause/Resume" },
    { ShortcutType::RecordStop,   "shortcut_recordstop",   "Alt+Shift+Q",  "tray.recordstop",  "Record Stop",            "shortcut.recordstop.label",   "Record Stop" },
    { ShortcutType::TogglePins,   "shortcut_togglepins",   "Alt+Shift+P",  "tray.togglepins",  "Toggle All Pins",        "shortcut.togglepins.label",   "Toggle All Pins" },
    { ShortcutType::ColorPicker,  "shortcut_colorpicker",  "Alt+C",        "tray.colorpicker", "Color Picker",           "shortcut.colorpicker.label",  "Color Picker" },
};
```

每个配置项包含：类型枚举、配置文件键名、默认快捷键、托盘菜单翻译键、托盘菜单回退文案、设置页标签翻译键、设置页标签回退文案。

---

## 二、标注工具（固定）

截图或录屏选区完成（`Captured` / `Locked` 状态）后生效，以及 PinWindow 进入标注模式后生效。数字键与标注工具一一对应（工具 ID 与 `ToolId` 枚举值 0-7 对应）：

| 快捷键 | 功能 | 说明 |
|---|---|---|
| `` ` `` | 切换截图/录屏模式 | 反引号（数字 1 左侧）；仅 SnipScreen 生效（PinWindow 空实现），选区前后均可切换；录屏进行中禁止切换，选区中央提示 2 秒 |
| `1` | 矩形 | `Rectangle` (0) |
| `2` | 椭圆 | `Ellipse` (1) |
| `3` | 箭头 | `Arrow` (2) |
| `4` | 画笔 | `Pen` (3) |
| `5` | 直线 | `Line` (4) |
| `6` | 文本 | `Text` (5) |
| `7` | 马赛克 | `Mosaic` (6) |
| `8` | 橡皮擦 | `Eraser` (7) |

> 按下数字键会触发完整的工具切换副作用链（按钮选中态、子工具栏弹出、当前工具切换），与鼠标点击工具按钮效果完全一致。截图模式与录屏模式均生效。

---

## 三、标注操作（固定）

截图或录屏选区完成（`Captured` / `Locked` 状态）后生效，以及 PinWindow 标注模式下生效。除 `Enter`/`Return` 外，所有标注快捷键由 `AnnotationShortcutController` 统一注册管理（Enter/Return 由 SnipScreen 在 `initAnnotationShortcuts` 中直接注册，截图模式专属），通过 `IShortcutHandler` 策略接口回调到 SnipScreen 或 PinWindow 的具体实现。

### 3.1 通用操作

| 快捷键 | 功能 | 说明 |
|---|---|---|
| `Enter` / `Return` | 复制并退出 | 选区完成后复制截图到剪贴板并退出（仅截图模式） |
| `Ctrl+C` | 复制到剪贴板 | 复制当前内容（截图模式复制后退出，PinWindow 仅复制不关闭） |
| `Esc` | 取消 | 滚动截图进行中先取消长截图 → 取消文本编辑 → 取消录制 → 退出截图（按优先级逐级处理） |
| `Ctrl+S` | 保存到文件 | 将当前选区截图保存为文件 |
| `Ctrl+Z` | 撤销标注 | 撤销最近一次标注操作 |
| `Ctrl+Y` | 重做标注 | 重做最近一次撤销的标注 |
| `Ctrl+Shift+Z` | 重做标注 | 与 `Ctrl+Y` 等效，兼容不同习惯 |
| `F5` | 刷新截图 | 重新抓取屏幕内容，保留当前选区位置；仅 SnipScreen 有效（PinWindow 空实现），且录屏进行中同样触发重新抓屏 |

### 3.2 画笔属性调整

| 快捷键 | 功能 | 说明 |
|---|---|---|
| `[` | 画笔宽度 -1 | 范围 1-20（`kMinPenWidth` ~ `kMaxPenWidth`），与子工具栏滑块同步 |
| `]` | 画笔宽度 +1 | 范围 1-20，与子工具栏滑块同步 |
| `Tab` | 循环切换颜色 | 按工具栏颜色面板顺序切换，末尾回绕到首个颜色 |

### 3.3 清除标注

| 快捷键 | 功能 |
|---|---|
| `Delete` | 清除所有标注 |
| `Backspace` | 清除所有标注 |

### 3.4 修饰键约束（绘制时按住）

绘制矩形、椭圆、箭头、直线时，按住修饰键可约束标注形状：

| 修饰键 | 功能 | 说明 |
|---|---|---|
| `Shift` | 等比约束 | 矩形 → 正方形；椭圆 → 圆；箭头 → 等比；**直线 → 吸附到 0°/45°/90°/135°** |
| `Alt` | 中心绘制 | 按下点（起点）变为对称中心，标注向两侧对称延伸 |
| `Shift+Alt` | 组合约束 | 先 Shift 等比，再 Alt 中心化（基于等比后的形状） |

> 修饰键仅对矩形/椭圆/箭头/直线生效，画笔/文本/马赛克/橡皮擦不受影响。
> 约束后的起止点会自动限制在绘制区域（选区 / 贴图窗口）内，标注不会越界。

**算法详见**：[5. 修饰键约束算法](#5-修饰键约束算法)

### 3.5 文本编辑冲突处理

反引号 `` ` ``、数字键、`[`/`]`、`Tab`、`Delete`/`Backspace`、`Ctrl+C` 等裸键快捷键在文本编辑框（`OverlayTextEdit`）获得焦点时会与文本输入冲突。`AnnotationShortcutController` 通过 `m_bareKeyShortcuts` 列表统一管理：

- 文本编辑框获得焦点时调用 `setBareKeysEnabled(false)` 禁用裸键
- 文本编辑框关闭时调用 `setBareKeysEnabled(true)` 恢复

`Ctrl+S`、`Ctrl+Z`、`Ctrl+Y`、`Ctrl+Shift+Z`、`Esc`、`F5` 等带修饰键的快捷键不受影响，无需禁用。

---

## 四、贴图快捷键（固定）

PinWindow（贴图窗口）激活时生效。这些快捷键为固定约定，不进设置界面。注意：复制/保存快捷键（4.1）仅在**标注模式**下注册生效；非标注模式仅方向键移动窗口可用（见 4.2）。

### 4.1 复制与保存

| 快捷键 | 功能 | 说明 |
|---|---|---|
| `Ctrl+C` | 复制图片 | 复制含标注的贴图到剪贴板（仅标注模式下生效） |
| `Ctrl+S` | 保存图片 | 弹出保存对话框，将含标注的贴图保存为文件（仅标注模式下生效） |

> 这两个快捷键由 `AnnotationShortcutController` 注册，仅在进入标注模式（右键菜单「标注」）后存在。非标注模式复制请用右键菜单「复制」，不依赖键盘。

### 4.2 窗口移动（仅非标注模式）

| 快捷键 | 功能 | 步长 |
|---|---|---|
| `←` / `→` / `↑` / `↓` | 移动窗口 | 1 像素 |
| `Ctrl+方向键` | 移动窗口 | 10 像素 |

> 标注模式下方向键让出给标注操作，不移动窗口；文本编辑框有焦点时方向键交给文本框处理光标移动。

### 4.3 标注模式操作

进入标注模式（右键菜单「标注」）后，`AnnotationShortcutController` 会被创建并注册全部标注快捷键：

| 快捷键 | 功能 |
|---|---|
| `1` - `8` | 切换标注工具（同[标注工具](#二标注工具固定)） |
| `Tab` | 循环切换颜色 |
| `[` / `]` | 画笔宽度 - / +（范围 1-20） |
| `Delete` / `Backspace` | 清除所有标注 |
| `Ctrl+Z` | 撤销标注 |
| `Ctrl+Shift+Z` | 重做标注 |
| `Ctrl+Y` | 重做标注 |

### 4.4 修饰键约束（绘制时按住）

进入标注模式后，绘制矩形、椭圆、箭头、直线时按住修饰键可约束标注形状，行为与截图标注完全一致（见 [3.4 修饰键约束](#34-修饰键约束绘制时按住)）。

### 4.5 退出与关闭

| 快捷键 | 功能 | 说明 |
|---|---|---|
| `Esc` | 退出标注模式 / 关闭窗口 | 标注模式：退出标注（窗口保留）；非标注模式：关闭贴图窗口（窗口激活时） |

> `Esc` 有两个来源：标注模式下由 `AnnotationShortcutController` 注册（取消文本编辑 / 退出标注）；非标注模式由 PinWindow 构造时创建的常驻 Esc 快捷键 `m_escCloseShortcut` 负责（`onCancel` → `close()`），进入标注模式时禁用、退出时恢复，避免与控制器同键歧义触发。

### 4.6 鼠标操作（补充）

| 操作 | 功能 |
|---|---|
| 左键双击 | 关闭贴图窗口（标注模式下双击不关闭） |
| 左键拖动 | 移动贴图窗口 |
| 右键点击 | 弹出菜单（复制 / 标注 / OCR / 翻译 / 保存） |
| 滚轮滚动 | 缩放贴图（每次 ±10%，标注与图像同步缩放） |

---

## 五、桌面宠物 / 晾衣绳交互（固定）

桌面宠物（PetWindow）与晾衣绳（ClotheslineWindow）的交互约定为固定行为，不进设置界面。宠物本体无键盘快捷键。

### 5.1 宠物（PetWindow）

| 操作 | 功能 |
|---|---|
| 左键单击 | 打开 / 收起晾衣绳（按移动距离与拖动区分） |
| 左键拖动 | 移动宠物位置（松手后持久化，设置页可一键重置） |

### 5.2 晾衣绳（ClotheslineWindow）

| 快捷键 / 操作 | 功能 |
|---|---|
| `Esc` | 关闭晾衣绳 |
| 双击空白区域 | 隐藏晾衣绳（卡片/关闭按钮/调整区上双击不触发） |
| 左键单击卡片 | 复制内容到剪贴板（文本复制经去重标记不重复入库） |
| 右键点击卡片 | 弹出悬停预览的右键菜单（复制/标注/文字识别/翻译） |
| 左键拖动空白 | 移动窗口 |
| 边缘 / 四角拖动 | 调整窗口大小 |
| 应用内其他窗口点击 | 不关闭（设置/历史/贴图/标注/OCR/翻译等窗口上的交互一律不影响晾衣绳） |

> 晾衣绳为常驻面板，关闭只走显式途径（× / Esc / 双击空白 / 再次点击宠物）；点击桌面或其他应用的事件不会进入本进程，无需处理。

### 5.3 卡片悬停预览（CardPreviewPopup）

| 快捷键 / 操作 | 功能 |
|---|---|
| 悬停卡片 | 弹出放大预览（图片加载原图，文本自动换行） |
| 滚轮 | 缩放预览（0.2–10 倍，文本同步调整字号） |
| 右键 | 弹出菜单：复制 / 标注（创建贴图并进入标注模式）/ 文字识别 / 翻译（标注、文字识别仅图片卡片有；文本卡片菜单只有 复制 / 翻译） |

---

## 附：选区阶段操作（截图/录屏选区完成后）

选区绘制完成后（`Captured` 状态），可用以下快捷键微调选区（实现在 `Selector::registerShortcuts`）：

| 快捷键 | 功能 | 说明 |
|---|---|---|
| `W` / `A` / `S` / `D` | 移动选区 | 像素级平移整个选区（上/左/下/右，±1px） |
| `方向键` | 移动选区 | 同 WASD，像素级平移（±1px） |
| `Ctrl+方向键` | 扩大选区 | 像素级外扩对应边缘（±1px） |
| `Shift+方向键` | 缩小选区 | 像素级内缩对应边缘（±1px） |
| `Ctrl+A` | 全屏选区 | 依次升级：当前窗口/矩形 → 所在显示器 → 整个桌面 |
| 鼠标拖动 | 重绘选区 | 重新绘制选区范围 |

> **时机例外**：`Ctrl+A`（升级窗口链）在选区绘制完成前同样可用；其余 WASD/方向键/`Ctrl+方向键`/`Shift+方向键` 均要求选区绘制完成后（`Captured` 状态）才生效。

### 取色放大镜（选区吸附/绘制阶段，固定）

选区处于吸附（跟随鼠标自动高亮目标）或拖拽绘制阶段时，取色放大镜自动跟随光标（像素来自冻结的截图背景），信息条显示颜色值、光标坐标与操作提示；选区完成（`Captured`）后自动隐藏（实现在 `Selector`，可开关见 [屏幕取色功能技术文档](color-picker.md)）：

| 快捷键 | 功能 | 说明 |
|---|---|---|
| `C` | 复制颜色 | 复制放大镜当前取色像素的颜色（按当前格式，如 `#FF5733`），光标处显示「已复制」提示 |
| `Shift+滚轮` | 切换格式 | 循环切换 HEX → RGB → HSL（普通滚轮留给吸附层级切换，`Tab` 被标注「循环换色」占用） |

### 滚动截图（选区完成后，固定）

选区完成后，可通过工具栏「长截图」按钮（左键垂直，右键菜单可选水平）或以下快捷键进入滚动截图：

| 快捷键 | 功能 | 说明 |
|---|---|---|
| `V` | 垂直滚动截图 | 以当前选区为捕获区域，向下滚动页面 |
| `H` | 水平滚动截图 | 以当前选区为捕获区域，向右滚动页面 |
| `Enter` | 完成拼接 | 提示条获得焦点时有效；结果以贴图窗口展示 |
| `Esc` | 取消 | 提示条获得焦点时有效；放弃本次长截图 |

滚动截图期间，鼠标滚轮落在选区上会透传给下层应用，用于滚动真实页面；提示条位于选区外侧，不会被拍入长图。长截图进行中，在提示条上按 `V`/`H` 可随时切换滚动方向（垂直/水平）。

---

## 5. 修饰键约束算法

修饰键约束的核心算法在 `AnnotationManager::applyModifierConstraints` 中统一实现（静态方法）；调用入口统一收敛在 `AnnotationInteractionHandler::handleMouseMove`（以 `m_annotationAnchor` 为基准点调用约束），截图（SnipScreen）与贴图（PinWindow）共用同一份交互处理代码。

### 5.1 Shift 等比约束

**矩形/椭圆/箭头**：以起点为基准，取 `dx`/`dy` 绝对值较大者为主轴，另一轴拉到等长（保持符号）。

```
adx = |dx|, ady = |dy|
if adx >= ady: dy = sign(dy) * adx
else:          dx = sign(dx) * ady
```

**直线**：吸附到 0°/45°/90°/135° 方向。

```
angle = atan2(dy, dx) * 180 / π
snapped = round(angle / 45) * 45
len = hypot(dx, dy)
end = start + (cos(snapped) * len, sin(snapped) * len)
```

### 5.2 Alt 中心绘制

按下点 `start` 变为对称中心，标注向两侧延伸 `offset`：

```
offset = current - start
start_new = start - offset
end_new   = start + offset
```

### 5.3 Shift+Alt 组合约束

先 Shift 等比（基于原始 `start`）→ 再 Alt 中心化（用 Shift 后的 `end`）。

### 5.4 越界保护

所有约束均在选区 `selection` 内求解，保证变换后的 `start`/`end` 不会超出选区：

- **Shift 等比**：按各方向允许的最大比例 `scale` 同步收缩 `dx`/`dy`，保持等比。
- **Line 45° 吸附**：沿吸附方向取各轴允许的最大长度收缩 `len`。
- **Alt 中心**：对 `offset` 做双向 clamp（`|offset.x| ≤ maxX`, `|offset.y| ≤ maxY`），保持对称性。

---

## 6. 架构设计

### 6.1 类图

```mermaid
classDiagram
    class ShortcutManager {
        -ShortcutRegistry m_registry
        -TrayMenuBuilder* m_trayBuilder
        -SnipScreen* m_snipScreen
        -HistoryWindow* m_historyWindow
        +void initialize(SnipScreen*, HistoryWindow*)
        +int registerAll()
        +void unregisterAll()
        +bool update(ShortcutType, QKeySequence)
        +bool updateFromUiString(typeStr, keySequence)
        +QList getAllConfigs()
        +QKeySequence reset(ShortcutType)
        +QKeySequence getSequence(ShortcutType)
        +void buildTrayMenu(...)
        +void refreshTrayMenu()
        +void retranslateTrayMenu()
        +shortcutChanged(ShortcutType, QKeySequence) signal
    }

    class ShortcutRegistry {
        -QHash~ShortcutType, GlobalShortcut*~ m_shortcuts
        -QHash~ShortcutType, function~ m_callbacks
        +bool registerShortcut(ShortcutType, callback)
        +bool update(ShortcutType, QKeySequence)
        +void unregisterShortcut(ShortcutType)
        +void unregisterAll()
        +GlobalShortcut* get(ShortcutType)
    }

    class GlobalShortcut {
        -int m_hotkeyId
        -function m_callback
        -bool m_isRegistered
        +bool registerShortcut(keySequence, callback)
        +void unregisterShortcut()
        +bool updateShortcut(newKeySequence)
        +void triggerCallback()
        +void setFnKeyCallback(callback)
        +bool nativeEventFilter(eventType, message, result)
        -bool nativeRegister(modifiers, key)
        -void nativeUnregister()
    }

    class AnnotationShortcutController {
        -QWidget* m_parent
        -IShortcutHandler* m_handler
        -QList~QShortcut*~ m_allShortcuts
        -QList~QShortcut*~ m_bareKeyShortcuts
        +void setBareKeysEnabled(bool)
        +void unregisterAll()
        -void registerAll()
        -QShortcut* registerShortcut(key, slot, isBareKey, checkCanAnnotate)
    }

    class IShortcutHandler {
        <<interface>>
        +bool canAnnotate()
        +void onToolSwitch(int)
        +void onCopy()
        +void onSave()
        +void onUndo()
        +void onRedo()
        +void onClear()
        +void onPenWidthChange(int)
        +void onCycleColor()
        +void onCancel()
        +void onRefresh()
        +void onSwitchMode()
    }

    class TrayMenuBuilder {
        -QMenu* m_menu
        -QHash~ShortcutType, QAction*~ m_actions
        +void build(menu, snipScreen, historyWindow, settingsWindow)
        +void refresh()
        +void refresh(ShortcutType, QKeySequence)
        +void retranslate()
    }

    class SnipScreen {
        -Selector* m_selector
        -ScreenshotToolBar* m_toolbar
        -RecordingToolBar* m_recordingToolbar
        -AnnotationManager m_annotationManager
        -AnnotationShortcutController* m_annotationController
        +void start()
        +void startRecording()
        +void grabFullscreen()
        +void grabActiveWindow()
        +void togglePauseRecording()
        +void stopRecording()
    }

    class PinWindow {
        -AnnotationManager m_annotationManager
        -PinAnnotationToolBar* m_toolBar
        -AnnotationShortcutController* m_annotationController
        -bool m_annotationMode
        +static void toggleAll()
        +void enterAnnotationMode()
        +void exitAnnotationMode()
    }

    class Selector {
        +void registerShortcuts()
        +void translateSelection(dx, dy)
        +void marginsSelection(left, top, right, bottom)
    }

    class AnnotationManager {
        +static void applyModifierConstraints(start, end, mods, tool, selection)
    }

    class SettingsShortcutsTab {
        -QGroupBox* m_shortcutGroupGlobal
        -QGroupBox* m_shortcutGroupTools
        -QGroupBox* m_shortcutGroupAnnotation
        -QGroupBox* m_shortcutGroupPinWindow
        -QScrollArea* m_shortcutsScrollArea
        +void setupUi()
        +void addShortcutRow(layout, row, action, configKey, defaultKey, trKey, fallback)
        +void addFixedShortcutRow(layout, row, trKey, fallback, keys)
        +void retranslateUi()
        +void refreshStyles()
        +shortcutChanged(action, keySequence) signal
    }

    note for SettingsShortcutsTab "从 SettingsWindow 拆分而来：快捷键选项卡的行生成/<br/>重翻译/样式刷新内聚于此；SettingsWindow 仅转发<br/>shortcutChanged 信号给 ShortcutManager"

    ShortcutManager o-- ShortcutRegistry : 组合
    ShortcutManager o-- TrayMenuBuilder : 组合
    ShortcutRegistry o-- GlobalShortcut : 拥有
    ShortcutManager <|.. SettingsShortcutsTab : 配置变更触发
    AnnotationShortcutController --> IShortcutHandler : 策略引用
    SnipScreen ..|> IShortcutHandler : 实现
    PinWindow ..|> IShortcutHandler : 实现
    SnipScreen --> Selector : 选区快捷键
    SnipScreen --> AnnotationManager : 修饰键约束
    PinWindow --> AnnotationManager : 修饰键约束
    TrayMenuBuilder --> ShortcutTypes : 读取配置
```

### 6.2 全局热键注册时序图

#### 启动时批量注册（ShortcutManager::registerAll）

```mermaid
sequenceDiagram
    participant Main as main.cpp
    participant SM as ShortcutManager
    participant SR as ShortcutRegistry
    participant GS as GlobalShortcut
    participant OS as 操作系统
    participant SS as SnipScreen

    Main->>SM: initialize(snipScreen, historyWindow)
    Main->>SM: registerAll()
    SM->>SM: 遍历 kShortcutConfigs[] 数据表
    
    loop 每种快捷键类型 (Snip→Record→History→Pin→Fullscreen→ActiveWindow→RecordPause→RecordStop→TogglePins)
        SM->>SR: registerShortcut(type, callback)
        SR->>SR: 从数据表读取配置
        SR->>SR: 从 QSettings 读取键位序列
        SR->>GS: new GlobalShortcut(parent=this)
        SR->>GS: registerShortcut(sequence, callback)
        GS->>GS: nativeRegister(modifiers, key)
        alt Windows
            GS->>OS: RegisterHotKey(NULL, id, mod, vk)
        else macOS
            GS->>OS: RegisterEventHotKey（Carbon，免辅助功能权限）
        end
        OS-->>GS: 成功
        GS-->>SR: true
    end
    
    SR-->>SM: 注册成功数量
    SM-->>Main: 返回注册数量
```

#### 用户触发全局热键

```mermaid
sequenceDiagram
    participant OS as 操作系统
    participant GS as GlobalShortcut
    participant SR as ShortcutRegistry
    participant SM as ShortcutManager
    participant SS as SnipScreen

    Note over OS,SS: 用户按下 Alt+Q
    OS->>GS: WM_HOTKEY / Carbon kEventHotKeyPressed 事件
    GS->>GS: Windows: nativeEventFilter() 拦截<br/>macOS: Carbon 处理器查表后经 QueuedConnection 切回主线程
    GS->>GS: triggerCallback() 校验已注册
    GS->>SS: m_callback() → start()
```

#### 设置界面修改快捷键

```mermaid
sequenceDiagram
    participant SW as SettingsWindow
    participant SM as ShortcutManager
    participant SR as ShortcutRegistry
    participant GS as GlobalShortcut
    participant TB as TrayMenuBuilder

    SW->>SM: updateFromUiString("snip", "Alt+T")
    SM->>SM: 解析字符串为 ShortcutType 枚举
    SM->>SR: update(Snip, QKeySequence("Alt+T"))
    SR->>SR: 写回 QSettings 并 sync
    SR->>GS: updateShortcut("Alt+T")
    GS->>GS: unregisterShortcut() + registerShortcut(newSeq, callback)
    GS-->>SR: true
    SR-->>SM: true
    SM->>SM: emit shortcutChanged(Snip, "Alt+T")
    SM->>TB: refresh(Snip, "Alt+T")
    TB->>TB: 更新菜单项显示文本为 "Capture (Alt+T)"
```

### 6.3 标注快捷键注册时序图（AnnotationShortcutController）

```mermaid
sequenceDiagram
    participant SS as SnipScreen/PinWindow
    participant AC as AnnotationShortcutController
    participant QS as QShortcut
    participant TB as BaseToolBar

    SS->>AC: new AnnotationShortcutController(parent, handler)
    AC->>AC: registerAll()
    
    rect rgb(240, 248, 255)
        Note over AC: 1. 操作类快捷键（带修饰键 + Esc + F5）
        AC->>QS: new QShortcut(Ctrl+C, parent)
        AC->>QS: setContext(WindowShortcut)
        AC->>QS: connect(activated, handler->onCopy())
        Note over QS: Ctrl+C 加入 m_allShortcuts + m_bareKeyShortcuts
        
        AC->>QS: new QShortcut(Ctrl+S, parent)
        AC->>QS: connect(activated, handler->onSave())
        
        AC->>QS: new QShortcut(Ctrl+Z, parent)
        AC->>QS: connect(activated, handler->onUndo())
        
        AC->>QS: new QShortcut(Ctrl+Y, parent)
        AC->>QS: connect(activated, handler->onRedo())
        
        AC->>QS: new QShortcut(Ctrl+Shift+Z, parent)
        AC->>QS: connect(activated, handler->onRedo())
        
        AC->>QS: new QShortcut(Esc, parent)
        AC->>QS: connect(activated, handler->onCancel())
        Note over QS: Esc 不做 canAnnotate 检查
        
        AC->>QS: new QShortcut(F5, parent)
        AC->>QS: connect(activated, handler->onRefresh())
        Note over QS: F5 不做 canAnnotate 检查
        
        AC->>QS: new QShortcut(`, parent)
        AC->>QS: connect(activated, handler->onSwitchMode())
        Note over QS: 反引号（裸键，纳入冲突管理）<br/>选区前后均可切换，不做 canAnnotate 检查
    end
    
    rect rgb(240, 255, 240)
        Note over AC: 2. 工具切换快捷键（数字键 1-8，裸键）
        loop i = 0..7
            AC->>QS: new QShortcut(Key_1+i, parent)
            AC->>QS: connect(activated, handler->onToolSwitch(i))
            Note over QS: 数字键加入 m_allShortcuts + m_bareKeyShortcuts
        end
    end
    
    rect rgb(255, 250, 240)
        Note over AC: 3. 工具调整快捷键（裸键）
        AC->>QS: new QShortcut([, parent)
        AC->>QS: connect(activated, handler->onPenWidthChange(-1))
        
        AC->>QS: new QShortcut(], parent)
        AC->>QS: connect(activated, handler->onPenWidthChange(+1))
        
        AC->>QS: new QShortcut(Tab, parent)
        AC->>QS: connect(activated, handler->onCycleColor())
        
        AC->>QS: new QShortcut(Delete, parent)
        AC->>QS: connect(activated, handler->onClear())
        
        AC->>QS: new QShortcut(Backspace, parent)
        AC->>QS: connect(activated, handler->onClear())
    end

    Note over SS,TB: 用户按下数字键 1
    QS->>AC: activated()
    AC->>AC: 检查 canAnnotate()
    AC->>SS: handler->onToolSwitch(0)
    SS->>TB: selectAnnotationTool(0)
    TB->>TB: 按钮选中 + 弹出子工具栏
```

### 6.4 修饰键约束流程图

```mermaid
flowchart TD
    A[mousePressEvent 记录起点] --> B[mouseMoveEvent 鼠标移动]
    B --> C{按住 Shift?}
    
    C -->|是| D{工具类型?}
    D -->|Line| E[atan2 计算角度]
    E --> F[四舍五入到 45°]
    F --> G[沿吸附方向收缩 len 防越界]
    G --> H[finalEnd = start + cos/sin * len]
    
    D -->|Rect/Ellipse/Arrow| I[adx/ady 取大者为主轴]
    I --> J[另一轴拉到等长]
    J --> K[按选区边界比例 scale 收缩防越界]
    K --> L[finalEnd = start + dx*scale, dy*scale]
    
    C -->|否| M[finalEnd = current]
    
    H --> N{按住 Alt?}
    L --> N
    M --> N
    
    N -->|是| O[offset = finalEnd - start]
    O --> P[双向 clamp offset 到选区内]
    P --> Q[start = start - offset]
    Q --> R[finalEnd = start + offset]
    
    N -->|否| S[保持 start 不变]
    
    R --> T[兜底 clamp finalEnd 到选区]
    S --> T
    T --> U[updateLast 更新标注]
```

### 6.5 PinWindow 标注模式状态图

```mermaid
stateDiagram-v2
    [*] --> 非标注模式: 创建 PinWindow
    
    非标注模式 --> 标注模式: 右键菜单「标注」<br/>enterAnnotationMode()<br/>创建 AnnotationShortcutController
    
    标注模式 --> 非标注模式: ESC / 右键菜单「退出标注」<br/>exitAnnotationMode()<br/>销毁 AnnotationShortcutController
    
    非标注模式 --> [*]: 双击 / ESC<br/>close()<br/>（ESC 经常驻 m_escCloseShortcut）
    
    state 非标注模式 {
        [*] --> 窗口操作
        窗口操作: 方向键移动窗口<br/>Ctrl+方向键快速移动
    }
    
    state 标注模式 {
        [*] --> 标注绘制
        标注绘制: 1-8 切换工具<br/>[/] 画笔宽度<br/>Tab 循环颜色<br/>Delete 清除<br/>Ctrl+Z/Y 撤销重做<br/>Shift/Alt 约束
        标注绘制 --> 文本编辑: 选中文本工具点击
        文本编辑: 输入文字<br/>方向键移动光标<br/>裸键快捷键被禁用
        文本编辑 --> 标注绘制: Esc 取消编辑（文本放弃）
    }
```

### 6.6 快捷键选项卡 UI 结构

```mermaid
flowchart TD
    A[shortcutsTab 选项卡根容器] --> B[shortcutsTabLayout QVBoxLayout]
    B --> C[m_shortcutsScrollArea QScrollArea]
    C --> D[scrollContainer QWidget]
    D --> E[scrollLayout QVBoxLayout]
    
    E --> F[m_shortcutGroupGlobal<br/>全局热键·可配置]
    E --> G[m_shortcutGroupTools<br/>标注工具·固定]
    E --> H[m_shortcutGroupAnnotation<br/>标注操作·固定]
    E --> I[m_shortcutGroupPinWindow<br/>贴图快捷键·固定]
    E --> J[addStretch 弹性空间]
    
    F --> F1[addShortcutRow ×9<br/>snip/record/history/pin/fullscreen/<br/>activewindow/recordpause/<br/>recordstop/togglepins]
    
    G --> G1[addFixedShortcutRow ×9<br/>` 切换截图/录制 +<br/>1-8 对应 8 种标注工具]
    
    H --> H1[addFixedShortcutRow ×12<br/>复制/取消/保存/撤销/重做/<br/>刷新/画笔宽度-/画笔宽度+/<br/>循环颜色/清除/Shift约束/Alt中心]
    
    I --> I1[addFixedShortcutRow ×12<br/>复制/保存/撤销/重做/<br/>切工具/循环颜色/画笔宽度-/<br/>画笔宽度+/清除/移动/<br/>快速移动/退出]
```

### 6.7 文本编辑冲突处理时序图

数字键、`[`/`]`、`Tab`、`Delete`/`Backspace`、`Ctrl+C` 等裸键快捷键在文本编辑框获得焦点时会与文本输入冲突，`AnnotationShortcutController` 通过 `m_bareKeyShortcuts` 列表统一管理（反引号 `` ` `` 亦为裸键，同样纳入管理）。

```mermaid
sequenceDiagram
    participant User as 用户
    participant SS as SnipScreen/PinWindow
    participant AC as AnnotationShortcutController
    participant QS as QShortcut[]
    participant TE as OverlayTextEdit

    Note over SS,TE: 选区完成，标注快捷键已启用

    User->>TE: 选中文本工具，点击截图位置
    SS->>SS: createTextEdit(pos)
    TE->>TE: setFocus()
    SS->>AC: setBareKeysEnabled(false)
    AC->>QS: setEnabled(false) ×N
    Note over QS: 反引号/数字键/[/]/Tab/Delete/Backspace/Ctrl+C 禁用

    User->>TE: 输入文字（按键正常传递）
    Note over TE: 方向键移动光标<br/>数字键输入字符

    User->>TE: 按 Esc（取消编辑）
    SS->>SS: cancelTextEdit()
    Note over SS: 正在输入的文本被放弃<br/>（提交走点击外部/切换工具路径）
    SS->>AC: setBareKeysEnabled(true)
    AC->>QS: setEnabled(true) ×N
    Note over QS: 标注快捷键恢复

    User->>TE: 点击外部或切换工具（提交文本）
    SS->>SS: finalizeTextEdit()
```

---

## 7. 设计决策

### 7.1 全局热键 vs 应用内快捷键

| 维度 | 全局热键 | 应用内快捷键 |
|---|---|---|
| 注册方式 | 系统级 API（Windows: `RegisterHotKey`，macOS: Carbon `RegisterEventHotKey`） | `QShortcut`（由 `AnnotationShortcutController` 统一管理） |
| 触发条件 | 任意时刻，无需激活窗口 | 对应窗口激活且处于有效状态 |
| 可配置性 | ✅ 用户可在设置中自定义 | ❌ 固定约定，不进设置 |
| 冲突处理 | 系统级抢占，需避免与其他软件冲突 | 窗口级，仅窗口激活时生效 |
| 适用场景 | 截图/录屏/历史/贴图等启动操作 | 标注编辑、工具切换、画笔调整 |
| 管理类 | `ShortcutManager` → `ShortcutRegistry` → `GlobalShortcut` | `AnnotationShortcutController` → `IShortcutHandler` |

### 7.2 外观模式 + 注册表模式（全局热键架构）

采用三层架构管理全局热键：

1. **`ShortcutManager`**（外观模式 + 单例）：对外提供统一 API，协调 `ShortcutRegistry` 和 `TrayMenuBuilder`，发射 `shortcutChanged` 信号驱动观察者刷新。
2. **`ShortcutRegistry`**（注册表模式）：集中管理所有 `GlobalShortcut` 实例的生命周期、注册、更新、注销。以 `ShortcutType` 枚举为键，避免硬编码。
3. **`GlobalShortcut`**（跨平台实现）：封装 Windows `RegisterHotKey` 和 macOS Carbon `RegisterEventHotKey` 两种平台 API（后者无需"辅助功能"权限，相比旧 CGEventTap 方案开箱即用），提供统一的 `registerShortcut`/`unregisterShortcut`/`updateShortcut` 接口。

数据驱动配置：`ShortcutTypes.h` 中的 `kShortcutConfigs[]` 数据表统一定义所有快捷键的类型、配置键、默认值、托盘菜单文本，新增/删除快捷键只需修改此表。

### 7.3 策略模式 + 模板方法（标注快捷键架构）

采用统一控制器管理 SnipScreen 和 PinWindow 的标注快捷键：

1. **`IShortcutHandler`**（策略接口）：定义标注快捷键的语义动作集合（`onCopy`、`onSave`、`onUndo`、`onRedo` 等），SnipScreen 和 PinWindow 各自实现此接口。
2. **`AnnotationShortcutController`**（策略模式 + 模板方法）：持有 `IShortcutHandler` 引用，在指定父窗口上注册全部 `QShortcut`，统一处理：
   - 裸键冲突管理（文本编辑时禁用数字键/`[`/`]`/`Tab`/`Delete` 等）
   - `canAnnotate()` 前置状态检查
   - Esc/F5 等特殊快捷键不做状态检查
3. **生命周期**：SnipScreen 构造时创建（成员变量，跟随生命周期）；PinWindow 进入标注模式时创建（堆对象，退出时销毁）。

### 7.4 快捷键选项卡 4 分类设计

快捷键选项卡采用数据驱动的 4 分类结构，与代码实现一一对应：

1. **全局热键（可配置）**：10 个可自定义全局热键，通过 `addShortcutRow` 数据驱动创建 `QKeySequenceEdit` + OK/Cancel/Reset 三按钮。配置来自 `kShortcutConfigs[]` 数据表。
2. **标注工具（固定）**：9 行，通过 `addFixedShortcutRow` 添加，展示 `` ` ``（切换截图/录制）与数字键 1-8 对应工具。
3. **标注操作（固定）**：12 行，展示复制/取消/保存/撤销/重做/刷新/画笔宽度-/画笔宽度+/循环颜色/清除/Shift 约束/Alt 中心。
4. **贴图快捷键（固定）**：12 行，展示 PinWindow 的复制/保存/撤销/重做/切工具/循环颜色/画笔宽度-/画笔宽度+/清除/移动/快速移动/退出。

> 分类标题统一标注「（可配置）」或「（固定）」，明确区分可配置与固定约定。

### 7.5 修饰键约束共用实现

`AnnotationManager::applyModifierConstraints` 为静态方法，截图（SnipScreen）与贴图（PinWindow）共用同一份约束逻辑，调用入口统一收敛在 `AnnotationInteractionHandler::handleMouseMove`：

- **SnipScreen**：经事件过滤器将 MouseMove 事件转发给 `m_annotationHandler->handleMouseMove(...)`（SnipScreen 自身不在 `mouseMoveEvent` 中直接调用约束），处理内部传入选区 `m_selector->selected()` 作为 `selection` 参数。
- **PinWindow**：在 `mouseMoveEvent` 中调用 `m_annotationHandler->handleMouseMove(...)`，传入窗口矩形 `rect()` 作为 `selection` 参数。

鼠标按下点基准 `m_annotationAnchor` 保存于 `AnnotationInteractionHandler`（成员变量），避免逐帧读取 `lastAnnotation->start()` 导致的基准点漂移。

### 7.6 PinWindow 显隐切换

通过静态注册表 `PinWindow::s_instances` 跟踪所有存活实例，`toggleAll()` 实现一键隐藏/恢复，并用 `m_hiddenByToggle` 标记区分「被批量隐藏」与「用户主动关闭」。

### 7.7 托盘菜单数据驱动

`TrayMenuBuilder` 工厂方法从 `kShortcutConfigs[]` 数据表逐项创建菜单项，自动拼接「菜单文本 + (快捷键)」。通过监听 `ShortcutManager::shortcutChanged` 信号实现观察者模式自动刷新，用户在设置中修改快捷键后托盘菜单实时同步。

### 7.8 文本编辑冲突处理

反引号 `` ` ``、数字键、`[`/`]`、`Tab`、`Delete`/`Backspace`、`Ctrl+C` 等裸键快捷键在文本编辑框获得焦点时会与文本输入冲突。解决方案：

- `AnnotationShortcutController` 将裸键快捷键加入 `m_bareKeyShortcuts` 列表。
- 文本编辑框获得焦点时调用 `setBareKeysEnabled(false)` 禁用。
- 文本编辑框关闭时调用 `setBareKeysEnabled(true)` 恢复。

`Ctrl+S`、`Ctrl+Z`、`Ctrl+Y`、`Ctrl+Shift+Z`、`Esc`、`F5` 等带修饰键的快捷键不受影响，无需禁用。

### 7.9 跨平台支持

全局热键在 Windows 和 macOS 上使用不同的原生 API 实现：

| 平台 | API | 实现文件 |
|---|---|---|
| Windows | `RegisterHotKey` / `UnregisterHotKey`（WM_HOTKEY 原生事件过滤） | `GlobalShortcut::nativeRegister` / `nativeUnregister` |
| macOS | Carbon `RegisterEventHotKey` / `UnregisterEventHotKey`（应用级事件处理器派发，免辅助功能权限） | `GlobalShortcut::nativeRegister` / `nativeUnregister` |
| Linux | 空实现（返回 false） | `GlobalShortcut::nativeRegister` / `nativeUnregister` |

macOS 的 `setFnKeyCallback` 接口在 Carbon 方案下仅保留兼容（Carbon 不支持 Fn 单独作修饰键注册全局热键），调用时写警告日志、不产生实际效果。

---

*文档版本: 3.2*
*最后更新: 2026-10-24*
*作者: QuickShot Team - chiangyang*

> **3.2 变更**：修正贴图首次定位（鼠标当前位置为中心）、活动窗口截图平台限制、Fn 组合说明、工具枚举名（`AnnotationType`→`ToolId`）、F5/贴图复制保存的生效条件、非标注模式 Esc 行为、选区微调时机（选区完成后，Ctrl+A 例外）；补充反引号裸键冲突管理、录屏中禁止切换工具、Esc 优先级含滚动截图、卡片右键菜单差异、长截图 V/H 切换方向、反引号注册时序；更新修饰键约束调用入口（`AnnotationInteractionHandler`）与 §6.1 类图归属（`SettingsShortcutsTab`）。

> **3.3 变更**：非标注模式 Esc 现可关闭贴图窗口（PinWindow 常驻 `m_escCloseShortcut` → `onCancel` → `close()`，标注模式期间禁用由控制器接管），§4.5 表格与 §6.5 状态图同步更新。
