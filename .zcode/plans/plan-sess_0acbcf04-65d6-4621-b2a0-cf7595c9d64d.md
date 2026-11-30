## 背景

QuickShot 主项目（Qt 6 C++ 截图录屏工具，v0.1.9.1）与官网 QuickShotWeb（Spring Boot 4 + 原生 HTML/CSS/JS 静态站）严重脱节。经全面分析，官网存在事实性错误和大量功能缺失：

**事实错误**：① 下载按钮全是空链接 `#`；② 写着"MIT 协议"（实际 GPLv3 + 商业双许可）；③ 写着"720p/1080p 预设"（实际为原始分辨率输出，无缩放损失）；④ 系统要求写"macOS 12+"（实际 Info.plist `LSMinimumSystemVersion=11.0`，录屏需 macOS 13+）。

**缺失功能**：长截图、4 引擎文字翻译、历史记录+晾衣绳、桌面宠物、GIF/MP4 录制、自动更新多渠道回退、隐私卖点（本地 OCR、API Key 加密存储）、快捷键体系。README.md 里 Gitee 链接指向不存在的 `gitee.com/juran/quick-shot`（实际为 `chiangyangNPU/quick-shot`）。

已确认：全面改版 + CSS 模拟演示图 + 增加繁體中文。

## 改动文件（均在 /Users/juran/MyFiles/Study/workspace/idea/QuickShotWeb）

| 文件 | 改动 |
|---|---|
| `src/main/resources/static/index.html` | 全面重构页面结构 |
| `src/main/resources/static/css/style.css` | 新增板块样式（沿用现有设计 token：玻璃拟态、--accent 变量、data-animate 动画） |
| `src/main/resources/static/js/main.js` | 版本配置单点维护 + 动态构建下载链接 + 新演示图交互 |
| `src/main/resources/static/i18n/{zh,en,ja,ko}.js` | 全量更新键值（新增 ~130 键） |
| `src/main/resources/static/i18n/zh-TW.js` | **新增**，由简体转换生成 |
| `src/main/resources/static/i18n/i18n.js` | 注册 zh-TW；浏览器语言检测映射 `zh-hant/zh-tw/zh-hk` |
| `README.md`（Web 项目根） | 修正 Gitee 链接、更新页面结构表、新增"随新版本更新官网"说明 |

## 新页面结构

1. **导航**：功能 / 录制 / 桌面宠物 / 快捷键 / 下载 + GitHub、Gitee 图标链接 + 5 语言切换
2. **Hero**：徽章改"v0.1.9.1 · 开源免费"，副标题更新；数据改为：10+ 核心功能 / 4 翻译引擎 / 6 界面语言 / Win + macOS 双平台
3. **功能网格（12 卡）**：智能截图、长截图（滚动拼接/反向拼接/灵敏度三档）、标注工具、OCR（GPU 加速/多语言/多入口）、文字翻译（4 引擎/左图右文/语言即时切换）、贴图（滚轮缩放/Alt+P 历史分页/标注模式）、屏幕录制、历史记录（本地 SQLite/晾衣绳面板）、桌面宠物、灵活选区、快捷键自定义、个性化设置
4. **录屏板块（增强）**：要点改为原始分辨率、MP4/GIF、区域/窗口、实时标注、系统声音+麦克风独立开关、快照；保留并微调 CSS 演示窗口
5. **新增桌面宠物板块**：左文右图，CSS 模拟宠物悬浮窗（圆头小猫 + 待办气泡 + 晾衣绳卡片行动画），要点：16+2 造型/自定义图片、投喂动画、待办+番茄钟、定时推送、节日彩蛋
6. **新增隐私承诺条**：4 图标项——OCR 本地推理 / API Key 加密存储（DPAPI/Keychain）/ 历史仅本地 SQLite / 翻译首次隐私提示
7. **技术亮点（扩为 6 卡）**：高分屏适配、多显示器、6 界面语言、GPU 加速 OCR、自动更新（Gitee/GitHub/官网多渠道 + SHA256 校验）、原生 Qt 6 性能
8. **新增快捷键板块**：9 个全局热键表格（取自 docs/shortcuts.md：Alt+Q/S/H/P、Alt+Shift+F/W/S/Q/P），标注/贴图快捷键一句话带过 + 链接完整文档
9. **下载板块**：版本徽章 + Windows/macOS 直链（`github.com/ChiangyangNPU/quick-shot/releases/download/v0.1.9.1/…`，文件名与实际附件一致）+ Gitee Releases 入口 + 全部版本链接 + 系统要求（Windows 10+ / macOS 11+，录屏需 13+）+ macOS 未公证"右键→打开"提示 + GPLv3 + 商业授权链接
10. **页脚**：GitHub / Gitee / 文档 / 许可证链接 + 版权 chiangyang

## 关键实现

- **版本单点维护**：`main.js` 顶部 `const QUICKSHOT_VERSION = 'v0.1.9.1'`，动态填充下载 href 与版本徽章；页面加载后异步请求 GitHub Releases API 刷新版本号（限流/失败静默回退硬编码值），官网可随发布自更新
- **i18n**：新增约 130 键 × 5 词典；繁体由简体逐键转写（非机器直转，术语对齐应用内繁体文案）；`i18n.js` 的 `detectLang` 增加 `zh-hant|zh-tw|zh-hk` → `zh-TW`
- **CSS**：新增 `.pet-section`、`.privacy-strip`、`.shortcuts-table`（响应式横向滚动）、features-grid 保持现有 3 列自适应网格模式；动画复用 IntersectionObserver `data-animate` 机制，宠物演示加少量 CSS keyframes
- **SEO**：补 `<meta name="description">`、Open Graph 标签
- 不改动 Spring Boot 后端与构建配置，纯前端资源更新

## 验证

1. `./gradlew bootRun` 启动，浏览器打开 http://localhost:8080
2. 用 browser-use 逐屏检查：各板块渲染、5 语言切换抽查、375px 移动端布局、宠物/录屏演示动画
3. 键值完整性校验：脚本比对 HTML `data-i18n` 键集合与 5 个词典键集合，零缺失
4. `curl -I` 验证两个 GitHub 下载直链 302→200 可达
5. `./gradlew build` 确认打包正常