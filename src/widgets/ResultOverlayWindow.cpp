#include "ResultOverlayWindow.h"
#include "../translate/TranslateService.h"
#include "../translate/TranslateEngine.h"
#include "../translate/TranslateLanguages.h"
#include "../core/StyleManager.h"
#include "../core/TranslationManager.h"
#include "../core/ConfigManager.h"
#include "../utils/Utils.h"
#include "../log/Logger.h"
#include <QPainter>
#include <QPainterPath>
#include <QPaintEvent>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QTextEdit>
#include <QToolButton>
#include <QComboBox>
#include <QSettings>
#include <QSplitter>
#include <QSizeGrip>
#include <QFrame>
#include <QContextMenuEvent>
#include <QMenu>
#include <QAction>
#include <QActionGroup>
#include <QClipboard>
#include <QGuiApplication>
#include <QScreen>
#include <QDateTime>
#include <QTimer>
#include <QShortcut>
#include <QMouseEvent>
#include <QTextDocument>
#include <QScrollBar>
#include <QList>
#include <memory>

namespace {

/**
 * @brief 翻译窗口配色（跟随当前主题）
 * @author chiangyang
 */
struct TranslatePalette {
    QColor windowBg;     ///< 窗口背景色
    QColor headerBg;     ///< 标题栏/底部操作栏背景色
    QColor textBg;       ///< 文本区域背景色
    QColor border;       ///< 窗口边框色
    QColor divider;      ///< 分栏/分隔线颜色
    QColor imageBg;      ///< 原图区域背景色
    QColor textColor;    ///< 主文字颜色
    QColor titleColor;   ///< 标题文字颜色
    QColor subText;      ///< 次要文字颜色
    QColor actionHover;  ///< 底部按钮悬停背景色
    QColor actionPressed; ///< 底部按钮按下背景色
};

/**
 * @brief 按当前主题返回翻译窗口配色
 * @return 配色结构体
 * @author chiangyang
 */
TranslatePalette translatePalette() {
    if (StyleManager::themeMode() == StyleManager::ThemeMode::Dark) {
        return {QColor(32, 33, 36), QColor(43, 44, 47), QColor(28, 30, 34),
                QColor(60, 64, 67), QColor(60, 64, 67), QColor(24, 25, 27),
                QColor(232, 234, 237), QColor(232, 234, 237), QColor(154, 160, 166),
                QColor("#2d3e50"), QColor("#354b60")};
    }
    return {QColor("#f4f6f8"), QColor("#f8f9fb"), QColor("#ffffff"),
            QColor("#d9dee5"), QColor("#e2e6eb"), QColor("#eef1f4"),
            QColor("#26292e"), QColor("#1f2329"), QColor("#6b7280"),
            QColor("#e7f1fc"), QColor("#d8e8f8")};
}

/// 翻译窗口圆角半径（px），窗口本体与四角子控件共用，保证圆角边缘对齐
constexpr int kWindowRadius = 12;

/**
 * @brief 按当前主题刷新底部操作按钮的图标与文字样式
 * @param button 目标按钮
 * @param iconPath 图标资源路径
 * @param palette 配色
 * @author chiangyang
 */
void applyActionButtonStyle(QToolButton *button, const QString &iconPath,
                            const TranslatePalette &palette) {
    const QColor actionTextColor = StyleManager::getToolbarTextColor();
    button->setIcon(StyleManager::loadSvgIcon(iconPath, QSize(20, 20), actionTextColor));
    button->setStyleSheet(QString(
        "QToolButton{background:transparent;border:none;border-radius:6px;"
        "color:%1;font-size:10pt;padding:4px 6px;}"
        "QToolButton:hover{background:%2;}"
        "QToolButton:pressed{background:%3;}")
        .arg(actionTextColor.name(), palette.actionHover.name(), palette.actionPressed.name()));
}

/**
 * @brief 创建底部操作按钮（图标在上、文字在下）
 * @param iconPath 图标资源路径
 * @param text 按钮文字
 * @param parent 父控件
 * @return 创建好的工具按钮
 * @author chiangyang
 */
QToolButton *createActionButton(const QString &iconPath, const QString &text, QWidget *parent) {
    QToolButton *button = new QToolButton(parent);
    button->setProperty("iconPath", iconPath);
    button->setText(text);
    button->setIconSize(QSize(20, 20));
    button->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
    button->setCursor(Qt::PointingHandCursor);
    button->setFixedHeight(54);
    button->setMinimumWidth(76);
    return button;
}

} // namespace

QSet<ResultOverlayWindow *> ResultOverlayWindow::s_instances;

/**
 * @brief 主题切换时刷新所有存活结果窗口
 * @author chiangyang
 */
void ResultOverlayWindow::refreshAllTheme() {
    for (ResultOverlayWindow *window : s_instances) {
        window->refreshTheme();
    }
}

/**
 * @brief 原图显示控件：等比缩放并居中绘制截图
 * @author chiangyang
 */
class TranslateImageView : public QWidget {
public:
    /**
     * @brief 构造函数
     * @param pixmap 待显示的原图
     * @param bgColor 背景色
     * @param cornerRadius 左下角圆角半径（控件贴着窗口左下角，需与窗口圆角一致）
     * @param parent 父控件
     * @author chiangyang
     */
    TranslateImageView(const QPixmap &pixmap, const QColor &bgColor, int cornerRadius,
                       QWidget *parent = nullptr)
        : QWidget(parent), m_pixmap(pixmap), m_bgColor(bgColor), m_cornerRadius(cornerRadius) {
        setMinimumSize(120, 120);
    }

    /**
     * @brief 更新原图区域背景色
     * @param color 当前主题背景色
     * @author chiangyang
     */
    void setBackgroundColor(const QColor &color) {
        if (m_bgColor == color) return;
        m_bgColor = color;
        update();
    }

protected:
    /**
     * @brief 绘制事件：等比缩放原图并居中绘制
     * @param event 绘制事件
     * @author chiangyang
     */
    void paintEvent(QPaintEvent *event) override {
        Q_UNUSED(event);
        QPainter painter(this);
        // 本控件占据窗口左下角：背景按左下圆角裁剪，其余三角由标题栏/操作栏负责
        if (m_cornerRadius > 0) {
            const qreal r = m_cornerRadius;
            const qreal w = width();
            const qreal h = height();
            QPainterPath clip;
            clip.moveTo(0, 0);
            clip.lineTo(w, 0);
            clip.lineTo(w, h);
            clip.lineTo(r, h);
            clip.arcTo(QRectF(0, h - 2 * r, 2 * r, 2 * r), 270, -90);
            clip.closeSubpath();
            painter.setClipPath(clip);
        }
        painter.fillRect(rect(), m_bgColor);
        if (m_pixmap.isNull()) return;

        // 四周留白，原图按控件大小等比缩放后居中
        const int margin = 16;
        const QRect area = rect().adjusted(margin, margin, -margin, -margin);
        if (area.width() <= 0 || area.height() <= 0) return;

        const QSize scaledSize = m_pixmap.size().scaled(area.size(), Qt::KeepAspectRatio);
        const QPoint topLeft(area.left() + (area.width() - scaledSize.width()) / 2,
                             area.top() + (area.height() - scaledSize.height()) / 2);
        painter.setRenderHint(QPainter::SmoothPixmapTransform, true);
        painter.drawPixmap(QRect(topLeft, scaledSize), m_pixmap);
    }

private:
    QPixmap m_pixmap;  ///< 原图
    QColor m_bgColor;  ///< 背景色
    int m_cornerRadius = 0;  ///< 左下角圆角半径
};

/**
 * @brief 翻译窗口标题栏：按住拖动窗口，双击关闭
 * @author chiangyang
 */
class TranslateTitleBar : public QWidget {
public:
    /**
     * @brief 构造函数
     * @param target 被拖动的窗口
     * @param parent 父控件
     * @author chiangyang
     */
    explicit TranslateTitleBar(QWidget *target, QWidget *parent = nullptr)
        : QWidget(parent), m_target(target) {}

protected:
    /**
     * @brief 鼠标按下事件：记录拖动起点
     * @param event 鼠标事件
     * @author chiangyang
     */
    void mousePressEvent(QMouseEvent *event) override {
        if (event->button() == Qt::LeftButton) {
            m_dragging = true;
            m_dragOffset = event->globalPosition().toPoint() - m_target->frameGeometry().topLeft();
        }
    }

    /**
     * @brief 鼠标移动事件：拖动窗口
     * @param event 鼠标事件
     * @author chiangyang
     */
    void mouseMoveEvent(QMouseEvent *event) override {
        if (m_dragging) {
            m_target->move(event->globalPosition().toPoint() - m_dragOffset);
        }
    }

    /**
     * @brief 鼠标释放事件：结束拖动
     * @param event 鼠标事件
     * @author chiangyang
     */
    void mouseReleaseEvent(QMouseEvent *event) override {
        if (event->button() == Qt::LeftButton) {
            m_dragging = false;
        }
    }

    /**
     * @brief 鼠标双击事件：关闭窗口
     * @param event 鼠标事件
     * @author chiangyang
     */
    void mouseDoubleClickEvent(QMouseEvent *event) override {
        if (event->button() == Qt::LeftButton) {
            event->accept();
            m_target->close();
        }
    }

private:
    QWidget *m_target;    ///< 被拖动的窗口
    QPoint m_dragOffset;  ///< 拖动起始偏移
    bool m_dragging = false; ///< 是否正在拖动
};

/**
 * @brief 一站式批量翻译并显示翻译结果窗口
 * @param parent 父窗口（用于创建标签和信号接收者）
 * @param pixmap 截图原图（用于左侧原图显示）
 * @param texts 原文文本列表
 * @param overlayPos 结果窗口定位点（全局坐标，自动夹取到屏幕内）
 * @param labelRect 加载/错误标签的居中区域（parent 相对坐标）
 * @param onOverlayShown 翻译成功并显示结果窗口后的回调（可选，如 SnipScreen 退出截图框）
 * @author chiangyang
 */
void ResultOverlayWindow::translateAndShow(QWidget *parent,
                                              const QPixmap &pixmap,
                                              const QStringList &texts,
                                              const QPoint &overlayPos,
                                              const QRect &labelRect,
                                              std::function<void()> onOverlayShown) {
    if (!parent) return;

    TranslationManager *tm = TranslationManager::instance();

    // 创建"翻译中"加载提示标签（居中在 labelRect）
    QLabel *translatingLabel = new QLabel(tm->get("translate.translating", "Translating..."), parent);
    translatingLabel->setStyleSheet(StyleManager::getOcrLoadingLabelStyle());
    translatingLabel->setAlignment(Qt::AlignCenter);
    translatingLabel->adjustSize();
    translatingLabel->move(labelRect.x() + (labelRect.width() - translatingLabel->width()) / 2,
                           labelRect.y() + (labelRect.height() - translatingLabel->height()) / 2);
    translatingLabel->show();

    LOG_INFO(QString("ResultOverlayWindow: batch translation started, %1 segments").arg(texts.size()));

    // 连接 TranslateService 信号（一次性连接，任一信号触发后自动断开两者）
    TranslateService *ts = TranslateService::instance();
    auto connFinish = std::make_shared<QMetaObject::Connection>();
    auto connFail = std::make_shared<QMetaObject::Connection>();

    *connFinish = QObject::connect(ts, &TranslateService::batchFinished, parent,
            [pixmap, texts, overlayPos, translatingLabel, connFinish, connFail, onOverlayShown](
                const QStringList &translatedTexts) {
        QObject::disconnect(*connFinish);
        QObject::disconnect(*connFail);

        translatingLabel->hide();
        translatingLabel->deleteLater();

        auto *overlay = new ResultOverlayWindow(pixmap, texts, translatedTexts);

        // 结果窗口比截图选区更宽，定位点夹取到所在屏幕的可用区域内，避免超出屏幕
        QPoint pos = overlayPos;
        QScreen *screen = QGuiApplication::screenAt(overlayPos);
        if (!screen) screen = QGuiApplication::primaryScreen();
        if (screen) {
            const QRect avail = screen->availableGeometry();
            pos.setX(qBound(avail.left(), pos.x(), qMax(avail.left(), avail.right() - overlay->width() + 1)));
            pos.setY(qBound(avail.top(), pos.y(), qMax(avail.top(), avail.bottom() - overlay->height() + 1)));
        }
        overlay->move(pos);
        overlay->show();
        overlay->setFocus();

        LOG_INFO("ResultOverlayWindow: result window shown after batch translation");

        // 翻译成功显示窗口后触发回调（如 SnipScreen 退出截图框，类似贴图完成后销毁截图框）
        if (onOverlayShown) {
            onOverlayShown();
        }
    });

    *connFail = QObject::connect(ts, &TranslateService::failed, parent,
            [parent, labelRect, translatingLabel, connFinish, connFail](
                TranslateEngine::TranslateError code, const QString &detail) {
        QObject::disconnect(*connFinish);
        QObject::disconnect(*connFail);

        translatingLabel->hide();
        translatingLabel->deleteLater();

        // 根据错误码显示本地化错误提示（3秒后自动消失）
        QString errMsg = TranslateService::errorMessage(code);

        QLabel *errLabel = new QLabel(errMsg, parent);
        errLabel->setStyleSheet(StyleManager::getOcrLoadingLabelStyle());
        errLabel->setAlignment(Qt::AlignCenter);
        errLabel->adjustSize();
        errLabel->move(labelRect.x() + (labelRect.width() - errLabel->width()) / 2,
                       labelRect.y() + (labelRect.height() - errLabel->height()) / 2);
        errLabel->show();
        QTimer::singleShot(3000, errLabel, &QWidget::deleteLater);

        LOG_WARNING(QString("ResultOverlayWindow: translate failed, code=%1, detail=%2")
                        .arg(static_cast<int>(code)).arg(detail));
    });

    ts->translateBatch(texts);
}

/**
 * @brief 构造函数
 * @param pixmap 截图原图
 * @param texts 原文文本列表
 * @param translatedTexts 译文文本列表
 * @param parent 父对象
 * @author chiangyang
 */
ResultOverlayWindow::ResultOverlayWindow(const QPixmap &pixmap,
                                               const QStringList &texts,
                                               const QStringList &translatedTexts,
                                               QWidget *parent)
    : QWidget(parent)
    , m_pixmap(pixmap)
    , m_texts(texts)
    , m_translatedTexts(translatedTexts)
    , m_viewMode(translatedTexts.isEmpty() ? Original : Translation) {
    s_instances.insert(this);
    LOG_INFO(QString("ResultOverlayWindow created, pixmap: %1x%2, segments: %3")
                 .arg(pixmap.width()).arg(pixmap.height()).arg(texts.size()));

    // 窗口标志：无边框、置顶、工具窗口；透明背景让圆角外的四角透出桌面
    setWindowFlags(Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint | Qt::Tool);
    setAttribute(Qt::WA_TranslucentBackground);
    setAttribute(Qt::WA_DeleteOnClose);
    setFocusPolicy(Qt::StrongFocus);
    // 最小尺寸：保证标题栏、文本区和底部按钮都完整可见
    setMinimumSize(360, 240);

    // 初始尺寸：有原图时原图宽度 + 右侧文本栏宽度；纯文本时用固定舒适尺寸
    const int headerHeight = 42;
    if (m_pixmap.isNull()) {
        resize(520, 420);
    } else {
        const int textPanelWidth = qBound(320, pixmap.width() / 2, 480);
        int windowWidth = pixmap.width() + textPanelWidth;
        int windowHeight = pixmap.height() + headerHeight;
        if (QScreen *screen = QGuiApplication::primaryScreen()) {
            const QRect available = screen->availableGeometry();
            windowWidth = qMin(windowWidth, int(available.width() * 0.85));
            windowHeight = qMin(windowHeight, int(available.height() * 0.85));
        }
        resize(qMax(640, windowWidth), qMax(400, windowHeight));
    }

    TranslationManager *tm = TranslationManager::instance();

    QVBoxLayout *rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(1, 1, 1, 1);
    rootLayout->setSpacing(0);

    // ============ 标题栏 ============
    TranslateTitleBar *titleBar = new TranslateTitleBar(this, this);
    m_titleBar = titleBar;
    titleBar->setObjectName("translateTitleBar");
    titleBar->setFixedHeight(headerHeight);

    QHBoxLayout *titleLayout = new QHBoxLayout(titleBar);
    titleLayout->setContentsMargins(14, 0, 8, 0);
    titleLayout->setSpacing(8);

    QLabel *titleLabel = new QLabel(
        m_translatedTexts.isEmpty()
            ? tm->get("ocr.title", "Text Recognition Result")
            : tm->get("translate.resultTitle", "Translation"), titleBar);
    m_titleLabel = titleLabel;
    titleLayout->addWidget(titleLabel);
    titleLayout->addStretch();

    // 目标语言切换：与设置页共用 translate/targetLang，切换后立即按新语言重译
    m_currentTargetLang = ConfigManager::instance()->getSettings()
                              ->value("translate/targetLang", "en")
                              .toString();
    m_langCombo = new QComboBox(titleBar);
    m_langCombo->setCursor(Qt::PointingHandCursor);
    // 与设置页、历史页等处的下拉框保持一致：统一样式 + 仅高亮选中项
    StyleManager::useHighlightOnlyPopup(m_langCombo);
    for (const TranslateLanguageOption &lang : translateTargetLanguageOptions()) {
        m_langCombo->addItem(QString::fromUtf8(lang.name), QString::fromLatin1(lang.code));
    }
    const int langIndex = m_langCombo->findData(m_currentTargetLang);
    if (langIndex >= 0) {
        m_langCombo->setCurrentIndex(langIndex);
    }
    connect(m_langCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int index) {
        const QString lang = m_langCombo->itemData(index).toString();
        if (lang.isEmpty() || lang == m_currentTargetLang) return;
        m_currentTargetLang = lang;
        ConfigManager::instance()->getSettings()->setValue("translate/targetLang", lang);
        retranslateTo(lang);
    });
    titleLayout->addWidget(m_langCombo, 0, Qt::AlignVCenter);

    QToolButton *closeButton = new QToolButton(titleBar);
    m_closeButton = closeButton;
    closeButton->setIconSize(QSize(14, 14));
    closeButton->setFixedSize(28, 28);
    closeButton->setCursor(Qt::PointingHandCursor);
    closeButton->setToolTip(tm->get("cancel", "Cancel"));
    connect(closeButton, &QToolButton::clicked, this, &QWidget::close);
    titleLayout->addWidget(closeButton, 0, Qt::AlignVCenter);

    rootLayout->addWidget(titleBar);

    // ============ 主体：有原图时左侧原图 / 右侧文本，无原图时单栏文本 ============
    QSplitter *splitter = nullptr;
    if (!m_pixmap.isNull()) {
        splitter = new QSplitter(Qt::Horizontal, this);
        splitter->setObjectName("translateSplitter");
        splitter->setHandleWidth(1);
        splitter->setChildrenCollapsible(false);
        m_splitter = splitter;
        rootLayout->addWidget(splitter, 1);

        m_imageView = new TranslateImageView(pixmap, QColor(), kWindowRadius, splitter);
        m_imageView->setMinimumWidth(120);
        m_imageView->installEventFilter(this);
    }

    QWidget *textPanel = new QWidget(splitter ? static_cast<QWidget*>(splitter) : this);
    textPanel->setObjectName("translateTextPanel");
    textPanel->setMinimumWidth(240);
    // 面板本身不铺底色：底色由文本区与底部操作栏分别绘制，避免方块盖住右下圆角
    textPanel->setStyleSheet(QStringLiteral("QWidget#translateTextPanel{background:transparent;}"));

    QVBoxLayout *textLayout = new QVBoxLayout(textPanel);
    textLayout->setContentsMargins(0, 0, 0, 0);
    textLayout->setSpacing(0);

    m_textView = new QTextEdit(textPanel);
    m_textView->setReadOnly(true);
    m_textView->setFrameShape(QFrame::NoFrame);
    m_textView->setTextInteractionFlags(Qt::TextSelectableByMouse | Qt::TextSelectableByKeyboard);
    m_textView->document()->setDocumentMargin(18);
    m_textView->viewport()->installEventFilter(this);
    textLayout->addWidget(m_textView, 1);

    QFrame *separator = new QFrame(textPanel);
    m_separator = separator;
    separator->setFixedHeight(1);
    textLayout->addWidget(separator);

    // 底部操作栏：复制全文 / 翻译 / 另存为图片 / 右下角缩放抓手
    m_actionBar = new QWidget(textPanel);
    QWidget *actionBar = m_actionBar;
    QHBoxLayout *actionLayout = new QHBoxLayout(actionBar);
    actionLayout->setContentsMargins(12, 6, 6, 6);
    actionLayout->setSpacing(6);
    actionLayout->addStretch();

    const bool ocrMode = m_translatedTexts.isEmpty();
    QToolButton *copyButton = createActionButton(
        ":/icons/copy.svg",
        ocrMode ? tm->get("ocr.copy", "Copy") : tm->get("translate.copyAll", "Copy All"),
        actionBar);
    connect(copyButton, &QToolButton::clicked, this, [this, ocrMode]() {
        // OCR 形态下复制原文，翻译形态下复制译文
        if (ocrMode) copyOriginal(); else copyTranslation();
    });
    actionLayout->addWidget(copyButton);

    // 翻译按钮：仅在尚无译文（OCR 结果形态）时显示
    m_translateButton = createActionButton(
        ":/icons/translate.svg", tm->get("ocr.translate", "Translate"), actionBar);
    m_translateButton->setVisible(ocrMode);
    connect(m_translateButton, &QToolButton::clicked, this, &ResultOverlayWindow::requestTranslate);
    actionLayout->addWidget(m_translateButton);

    // 另存为图片：仅在具备原图时显示
    m_saveButton = createActionButton(
        ":/icons/save.svg", tm->get("translate.saveAsImage", "Save as Image"), actionBar);
    m_saveButton->setVisible(!m_pixmap.isNull());
    connect(m_saveButton, &QToolButton::clicked, this, &ResultOverlayWindow::saveAsImage);
    actionLayout->addWidget(m_saveButton);

    QSizeGrip *sizeGrip = new QSizeGrip(actionBar);
    sizeGrip->setFixedSize(16, 16);
    actionLayout->addWidget(sizeGrip, 0, Qt::AlignRight | Qt::AlignBottom);

    textLayout->addWidget(actionBar);

    if (splitter) {
        splitter->setStretchFactor(0, 1);
        splitter->setStretchFactor(1, 0);
        const int textPanelWidth = qBound(320, pixmap.width() / 2, 480);
        splitter->setSizes(QList<int>() << qMax(120, width() - textPanelWidth - 2)
                                        << textPanelWidth);
    } else {
        // 纯文本单栏：文本面板铺满主体
        rootLayout->addWidget(textPanel, 1);
    }

    // 初次显示与后续主题切换共用同一套样式刷新逻辑
    refreshTheme();
    // 右侧文本按当前视图模式填充
    updateTextContent();

    // 边缘拖拽缩放：主要子控件铺满窗口，边缘按下事件会先落到它们身上，
    // 统一安装事件过滤器在 eventFilter 里识别边缘并接管
    const QList<QWidget *> resizeWatchers = {titleBar, textPanel, actionBar};
    for (QWidget *watcher : resizeWatchers) {
        watcher->installEventFilter(this);
    }

    // ESC 关闭（无论焦点在窗口还是文本编辑框都生效）
    QShortcut *escShortcut = new QShortcut(QKeySequence(Qt::Key_Escape), this);
    escShortcut->setContext(Qt::WidgetWithChildrenShortcut);
    connect(escShortcut, &QShortcut::activated, this, &QWidget::close);
}

/**
 * @brief 析构函数：从存活实例注册表移除当前窗口
 * @author chiangyang
 */
ResultOverlayWindow::~ResultOverlayWindow() {
    s_instances.remove(this);
}

/**
 * @brief 按当前主题刷新窗口、文本、图标与操作按钮样式
 * @author chiangyang
 */
void ResultOverlayWindow::refreshTheme() {
    const TranslatePalette palette = translatePalette();
    m_windowBg = palette.windowBg;
    m_borderColor = palette.border;

    if (m_titleBar) {
        m_titleBar->setStyleSheet(QString(
            "QWidget#translateTitleBar{background:%1;border-bottom:1px solid %2;"
            "border-top-left-radius:%3px;border-top-right-radius:%3px;}")
            .arg(palette.headerBg.name(), palette.divider.name()).arg(kWindowRadius));
    }
    if (m_titleLabel) {
        m_titleLabel->setStyleSheet(QString(
            "background:transparent;color:%1;font-size:12pt;font-weight:600;")
            .arg(palette.titleColor.name()));
    }
    if (m_langCombo) {
        m_langCombo->setStyleSheet(StyleManager::getSettingsComboBoxStyle() + QString(
            "QComboBox{border:1px solid %1;border-radius:5px;padding:3px 8px;}"
            "QComboBox:hover{border-color:%2;}")
            .arg(palette.border.name(), palette.subText.name()));
    }
    if (m_closeButton) {
        m_closeButton->setIcon(StyleManager::loadSvgIcon(
            ":/icons/close.svg", QSize(14, 14), palette.subText));
        m_closeButton->setStyleSheet(QString(
            "QToolButton{background:transparent;border:none;border-radius:4px;}"
            "QToolButton:hover{background:%1;}")
            .arg(StyleManager::getCloseButtonHoverColor().name()));
    }
    if (m_splitter) {
        m_splitter->setStyleSheet(QString(
            "QSplitter#translateSplitter::handle{background:%1;}")
            .arg(palette.divider.name()));
    }
    if (m_imageView) {
        m_imageView->setBackgroundColor(palette.imageBg);
    }
    if (m_textView) {
        m_textView->setStyleSheet(QString(
            "QTextEdit{background:%1;border:none;color:%2;font-size:11pt;}")
            .arg(palette.textBg.name(), palette.textColor.name()));
    }
    if (m_separator) {
        m_separator->setStyleSheet(QString("background:%1;").arg(palette.divider.name()));
    }
    if (m_actionBar) {
        m_actionBar->setStyleSheet(QString(
            "background:%1;border-bottom-right-radius:%2px;")
            .arg(palette.headerBg.name()).arg(kWindowRadius));
        const QList<QToolButton *> actionButtons = m_actionBar->findChildren<QToolButton *>();
        for (QToolButton *button : actionButtons) {
            applyActionButtonStyle(button, button->property("iconPath").toString(), palette);
        }
    }

    // 对照模式的 HTML 内含文字颜色，需要重建；保留滚动位置且不打断进行中的翻译提示
    if (m_viewMode == Both && !m_retranslating) {
        const int horizontalScroll = m_textView->horizontalScrollBar()->value();
        const int verticalScroll = m_textView->verticalScrollBar()->value();
        updateTextContent();
        m_textView->horizontalScrollBar()->setValue(horizontalScroll);
        m_textView->verticalScrollBar()->setValue(verticalScroll);
    }
    update();
}

/**
 * @brief 设置视图模式
 * @param mode 视图模式
 * @author chiangyang
 */
void ResultOverlayWindow::setViewMode(ViewMode mode) {
    if (m_viewMode == mode) return;
    m_viewMode = mode;
    updateTextContent();
    LOG_INFO(QString("ResultOverlayWindow: view mode changed to %1").arg(static_cast<int>(mode)));
}

/**
 * @brief 获取当前视图模式
 * @return 当前视图模式
 * @author chiangyang
 */
ResultOverlayWindow::ViewMode ResultOverlayWindow::viewMode() const {
    return m_viewMode;
}

/**
 * @brief 根据当前视图模式刷新右侧文本内容
 * @author chiangyang
 */
void ResultOverlayWindow::updateTextContent() {
    if (!m_textView) return;

    const TranslatePalette palette = translatePalette();

    switch (m_viewMode) {
    case Original:
        m_textView->setPlainText(m_texts.join("\n\n"));
        break;
    case Both: {
        // 对照模式：按段显示"原文（灰色小字）+ 译文（深色正文）"
        QString html;
        const int count = qMax(m_texts.size(), m_translatedTexts.size());
        for (int i = 0; i < count; ++i) {
            QString original = i < m_texts.size() ? m_texts.at(i) : QString();
            QString translated = i < m_translatedTexts.size() ? m_translatedTexts.at(i) : QString();
            // 先转义 HTML 特殊字符，再把换行替换为 <br/>，避免换行标记被转义
            original = original.toHtmlEscaped();
            original.replace('\n', "<br/>");
            translated = translated.toHtmlEscaped();
            translated.replace('\n', "<br/>");
            if (!original.isEmpty()) {
                html += QString("<p style=\"margin:0 0 4px 0;color:%1;font-size:9pt;\">%2</p>")
                            .arg(palette.subText.name(), original);
            }
            if (!translated.isEmpty()) {
                html += QString("<p style=\"margin:0 0 16px 0;color:%1;font-size:11pt;\">%2</p>")
                            .arg(palette.textColor.name(), translated);
            }
        }
        m_textView->setHtml(html);
        break;
    }
    case Translation:
    default:
        // 无译文（OCR 结果形态）时回退显示原文，避免空白
        m_textView->setPlainText(m_translatedTexts.isEmpty()
                                     ? m_texts.join("\n\n")
                                     : m_translatedTexts.join("\n\n"));
        break;
    }
}

/**
 * @brief 绘制事件：绘制窗口背景与边框
 * @param event 绘制事件
 * @author chiangyang
 */
void ResultOverlayWindow::paintEvent(QPaintEvent *event) {
    Q_UNUSED(event);
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);

    // 圆角矩形背景 + 描边：内缩 0.5px 让 1px 描边完整落在控件内
    QPainterPath path;
    path.addRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), kWindowRadius, kWindowRadius);
    painter.fillPath(path, m_windowBg);
    painter.setPen(QPen(m_borderColor, 1));
    painter.setBrush(Qt::NoBrush);
    painter.drawPath(path);
}

/**
 * @brief 右键菜单事件：视图切换、复制、另存、关闭
 * @param event 右键菜单事件
 * @author chiangyang
 */
void ResultOverlayWindow::contextMenuEvent(QContextMenuEvent *event) {
    showContextMenu(event->globalPos());
}

/**
 * @brief 弹出窗口右键菜单
 * @param globalPos 菜单弹出位置（全局坐标）
 * @author chiangyang
 */
void ResultOverlayWindow::showContextMenu(const QPoint &globalPos) {
    TranslationManager *tm = TranslationManager::instance();

    QMenu menu(this);
    menu.setWindowFlags(Qt::Popup | Qt::FramelessWindowHint);
    menu.setAttribute(Qt::WA_TranslucentBackground);
    menu.setStyleSheet(StyleManager::getMenuStyle());

    // 视图模式切换（单选，仅影响右侧文本内容）；无译文时只有原文可切换，整组隐藏
    const bool hasTranslation = !m_translatedTexts.isEmpty();
    if (hasTranslation) {
        QMenu *viewMenu = menu.addMenu(tm->get("translate.viewMode", "View"));
        QActionGroup *viewGroup = new QActionGroup(&menu);
        viewGroup->setExclusive(true);

        QAction *actOriginal = viewMenu->addAction(tm->get("translate.viewOriginal"));
        actOriginal->setCheckable(true);
        actOriginal->setChecked(m_viewMode == Original);
        viewGroup->addAction(actOriginal);

        QAction *actTranslation = viewMenu->addAction(tm->get("translate.viewTranslation"));
        actTranslation->setCheckable(true);
        actTranslation->setChecked(m_viewMode == Translation);
        viewGroup->addAction(actTranslation);

        QAction *actBoth = viewMenu->addAction(tm->get("translate.viewBoth"));
        actBoth->setCheckable(true);
        actBoth->setChecked(m_viewMode == Both);
        viewGroup->addAction(actBoth);

        connect(actOriginal, &QAction::triggered, this, [this]() { setViewMode(Original); });
        connect(actTranslation, &QAction::triggered, this, [this]() { setViewMode(Translation); });
        connect(actBoth, &QAction::triggered, this, [this]() { setViewMode(Both); });

        menu.addSeparator();
    }

    // 复制原文
    QAction *copyOriginalAction = menu.addAction(tm->get("translate.copyOriginal", "Copy Original"));
    connect(copyOriginalAction, &QAction::triggered, this, &ResultOverlayWindow::copyOriginal);

    // 复制译文（无译文时不提供）
    if (hasTranslation) {
        QAction *copyTranslationAction = menu.addAction(tm->get("translate.copyTranslation"));
        connect(copyTranslationAction, &QAction::triggered, this, &ResultOverlayWindow::copyTranslation);
    } else {
        // OCR 结果形态：提供翻译入口，与底部"翻译"按钮一致
        QAction *translateAction = menu.addAction(tm->get("ocr.translate", "Translate"));
        connect(translateAction, &QAction::triggered, this, &ResultOverlayWindow::requestTranslate);
    }

    // 另存为图片（无原图时不提供）
    if (!m_pixmap.isNull()) {
        QAction *saveAction = menu.addAction(tm->get("translate.saveAsImage", "Save as Image"));
        connect(saveAction, &QAction::triggered, this, &ResultOverlayWindow::saveAsImage);
    }

    menu.addSeparator();

    // 关闭
    QAction *closeAction = menu.addAction(tm->get("cancel"));
    connect(closeAction, &QAction::triggered, this, &QWidget::close);

    menu.exec(globalPos);
}

/**
 * @brief 事件过滤器：把原图与文本区域的右键事件转发给本窗口
 * @param watched 被监听的对象（原图控件或文本编辑框 viewport）
 * @param event 事件
 * @return true 表示已处理（仅对 ContextMenu 事件），false 表示继续传递
 * @author chiangyang
 */
bool ResultOverlayWindow::eventFilter(QObject *watched, QEvent *event) {
    // 子控件铺满窗口，边缘的按下/拖动/释放事件会先到达它们：
    // 这里按窗口局部坐标判断是否落在边缘区，命中则接管为窗口缩放
    auto *widget = qobject_cast<QWidget *>(watched);
    if (widget) {
        if (event->type() == QEvent::MouseButtonPress) {
            auto *mouseEvent = static_cast<QMouseEvent *>(event);
            if (mouseEvent->button() == Qt::LeftButton) {
                const QPoint pos = mapFromGlobal(mouseEvent->globalPosition().toPoint());
                const ResizeEdge edge = edgeAt(pos);
                if (edge != ResizeEdge::None) {
                    m_isResizing = true;
                    m_resizeEdge = edge;
                    m_resizeStartGeo = geometry();
                    m_resizeStartGlobal = mouseEvent->globalPosition().toPoint();
                    return true;
                }
            }
        } else if (event->type() == QEvent::MouseMove) {
            auto *mouseEvent = static_cast<QMouseEvent *>(event);
            if (m_isResizing) {
                setGeometry(resizedGeometry(mouseEvent->globalPosition().toPoint()));
                return true;
            }
            // 非拖拽时给出边缘调整光标提示；离开边缘恢复默认光标
            // （文本区自身的 I 形光标由其控件维护，这里不要强制覆盖）
            const QPoint pos = mapFromGlobal(mouseEvent->globalPosition().toPoint());
            const ResizeEdge edge = edgeAt(pos);
            if (edge != ResizeEdge::None) {
                setCursor(cursorForEdge(edge));
            } else {
                unsetCursor();
            }
        } else if (event->type() == QEvent::MouseButtonRelease) {
            if (m_isResizing) {
                m_isResizing = false;
                m_resizeEdge = ResizeEdge::None;
                return true;
            }
        }
    }

    if (event->type() == QEvent::ContextMenu
        && (watched == m_imageView
            || (m_textView && watched == m_textView->viewport()))) {
        auto *contextEvent = static_cast<QContextMenuEvent *>(event);
        showContextMenu(contextEvent->globalPos());
        return true;
    }
    return QWidget::eventFilter(watched, event);
}

/**
 * @brief 获取指定点（窗口局部坐标）落在哪条边缘
 * @param pos 窗口局部坐标
 * @author chiangyang
 */
ResultOverlayWindow::ResizeEdge ResultOverlayWindow::edgeAt(const QPoint &pos) const {
    const int margin = 10;
    const int x = pos.x();
    const int y = pos.y();
    const bool nearLeft = x < margin;
    const bool nearRight = x > width() - margin;
    const bool nearTop = y < margin;
    const bool nearBottom = y > height() - margin;

    if (nearTop && nearLeft) return ResizeEdge::TopLeft;
    if (nearTop && nearRight) return ResizeEdge::TopRight;
    if (nearBottom && nearLeft) return ResizeEdge::BottomLeft;
    if (nearBottom && nearRight) return ResizeEdge::BottomRight;
    if (nearLeft) return ResizeEdge::Left;
    if (nearRight) return ResizeEdge::Right;
    if (nearTop) return ResizeEdge::Top;
    if (nearBottom) return ResizeEdge::Bottom;
    return ResizeEdge::None;
}

/**
 * @brief 根据边缘类型获取对应光标形状
 * @param edge 边缘类型
 * @author chiangyang
 */
Qt::CursorShape ResultOverlayWindow::cursorForEdge(ResizeEdge edge) const {
    switch (edge) {
    case ResizeEdge::Left:
    case ResizeEdge::Right:
        return Qt::SizeHorCursor;
    case ResizeEdge::Top:
    case ResizeEdge::Bottom:
        return Qt::SizeVerCursor;
    case ResizeEdge::TopLeft:
    case ResizeEdge::BottomRight:
        return Qt::SizeFDiagCursor;
    case ResizeEdge::TopRight:
    case ResizeEdge::BottomLeft:
        return Qt::SizeBDiagCursor;
    default:
        return Qt::ArrowCursor;
    }
}

/**
 * @brief 依据当前全局鼠标位置计算调整后的窗口几何（含最小尺寸钳制）
 * @param globalPos 当前全局鼠标位置
 * @author chiangyang
 */
QRect ResultOverlayWindow::resizedGeometry(const QPoint &globalPos) const {
    const QPoint delta = globalPos - m_resizeStartGlobal;
    QRect geo = m_resizeStartGeo;
    switch (m_resizeEdge) {
    case ResizeEdge::TopLeft:     geo.setTopLeft(geo.topLeft() + delta); break;
    case ResizeEdge::TopRight:    geo.setTopRight(geo.topRight() + delta); break;
    case ResizeEdge::BottomLeft:  geo.setBottomLeft(geo.bottomLeft() + delta); break;
    case ResizeEdge::BottomRight: geo.setBottomRight(geo.bottomRight() + delta); break;
    case ResizeEdge::Top:         geo.setTop(geo.top() + delta.y()); break;
    case ResizeEdge::Bottom:      geo.setBottom(geo.bottom() + delta.y()); break;
    case ResizeEdge::Left:        geo.setLeft(geo.left() + delta.x()); break;
    case ResizeEdge::Right:       geo.setRight(geo.right() + delta.x()); break;
    default: break;
    }
    // 最小尺寸约束（按拖拽方向夹取，避免边反转）
    const bool fromLeft = (m_resizeEdge == ResizeEdge::Left || m_resizeEdge == ResizeEdge::TopLeft
                           || m_resizeEdge == ResizeEdge::BottomLeft);
    const bool fromTop = (m_resizeEdge == ResizeEdge::Top || m_resizeEdge == ResizeEdge::TopLeft
                          || m_resizeEdge == ResizeEdge::TopRight);
    const int minW = 360;
    const int minH = 240;
    if (geo.width() < minW) {
        if (fromLeft) geo.setLeft(geo.right() - minW);
        else geo.setRight(geo.left() + minW);
    }
    if (geo.height() < minH) {
        if (fromTop) geo.setTop(geo.bottom() - minH);
        else geo.setBottom(geo.top() + minH);
    }
    return geo;
}

/**
 * @brief 鼠标按下：窗口自身空白处也可发起边缘缩放
 * @param event 鼠标事件
 * @author chiangyang
 */
void ResultOverlayWindow::mousePressEvent(QMouseEvent *event) {
    if (event->button() == Qt::LeftButton) {
        const ResizeEdge edge = edgeAt(event->position().toPoint());
        if (edge != ResizeEdge::None) {
            m_isResizing = true;
            m_resizeEdge = edge;
            m_resizeStartGeo = geometry();
            m_resizeStartGlobal = event->globalPosition().toPoint();
            return;
        }
    }
    QWidget::mousePressEvent(event);
}

/**
 * @brief 鼠标移动：拖拽中调整窗口大小，否则更新边缘光标
 * @param event 鼠标事件
 * @author chiangyang
 */
void ResultOverlayWindow::mouseMoveEvent(QMouseEvent *event) {
    if (m_isResizing) {
        setGeometry(resizedGeometry(event->globalPosition().toPoint()));
        return;
    }
    const ResizeEdge edge = edgeAt(event->position().toPoint());
    if (edge != ResizeEdge::None) {
        setCursor(cursorForEdge(edge));
    } else {
        unsetCursor();
    }
    QWidget::mouseMoveEvent(event);
}

/**
 * @brief 鼠标释放：结束缩放
 * @param event 鼠标事件
 * @author chiangyang
 */
void ResultOverlayWindow::mouseReleaseEvent(QMouseEvent *event) {
    if (event->button() == Qt::LeftButton && m_isResizing) {
        m_isResizing = false;
        m_resizeEdge = ResizeEdge::None;
        return;
    }
    QWidget::mouseReleaseEvent(event);
}

/**
 * @brief 鼠标离开窗口：复位缩放光标
 * @param event 离开事件
 * @author chiangyang
 */
void ResultOverlayWindow::leaveEvent(QEvent *event) {
    if (!m_isResizing) {
        unsetCursor();
    }
    QWidget::leaveEvent(event);
}

/**
 * @brief 按当前有无译文/原图刷新标题、按钮与语言下拉可见性
 * @author chiangyang
 */
void ResultOverlayWindow::updateWindowState() {
    const bool hasTranslation = !m_translatedTexts.isEmpty();
    if (m_titleLabel) {
        TranslationManager *tm = TranslationManager::instance();
        m_titleLabel->setText(hasTranslation
                                  ? tm->get("translate.resultTitle", "Translation")
                                  : tm->get("ocr.title", "Text Recognition Result"));
    }
    if (m_translateButton) {
        m_translateButton->setVisible(!hasTranslation);
    }
    if (m_saveButton) {
        m_saveButton->setVisible(!m_pixmap.isNull());
    }
}

/**
 * @brief 发起翻译：隐私确认 → 批量翻译 → 成功后就地切换为译文视图
 * @author chiangyang
 */
void ResultOverlayWindow::requestTranslate() {
    if (m_texts.isEmpty() || m_retranslating) return;

    TranslationManager *tm = TranslationManager::instance();
    m_retranslating = true;
    if (m_textView) {
        m_textView->setPlainText(tm->get("translate.translating", "Translating..."));
    }

    TranslateService::checkEnabledAndPrivacyAsync(this, QRect(), [this](bool allowed) {
        if (!allowed) {
            m_retranslating = false;
            updateTextContent();
            return;
        }
        TranslateService *service = TranslateService::instance();
        connect(service, &TranslateService::batchFinished, this,
                [this, service](const QStringList &translatedTexts) {
            if (!m_retranslating) return;
            m_retranslating = false;
            disconnect(service, nullptr, this, nullptr);
            m_translatedTexts = translatedTexts;
            m_viewMode = Translation;
            updateTextContent();
            updateWindowState();
        });
        connect(service, &TranslateService::failed, this,
                [this, service](TranslateEngine::TranslateError code, const QString &) {
            if (!m_retranslating) return;
            m_retranslating = false;
            disconnect(service, nullptr, this, nullptr);
            if (m_textView) {
                m_textView->setPlainText(TranslateService::errorMessage(code));
            }
        });
        service->translateBatch(m_texts, QString(), m_currentTargetLang);
        LOG_INFO("ResultOverlayWindow: in-place translation started");
    });
}

/**
 * @brief 复制原文到剪贴板
 * @author chiangyang
 */
void ResultOverlayWindow::copyOriginal() {
    QClipboard *clipboard = QGuiApplication::clipboard();
    clipboard->setText(m_texts.join("\n"));
    LOG_INFO("ResultOverlayWindow: original text copied to clipboard");
}

/**
 * @brief 复制译文到剪贴板
 * @author chiangyang
 */
void ResultOverlayWindow::copyTranslation() {
    QClipboard *clipboard = QGuiApplication::clipboard();
    clipboard->setText(m_translatedTexts.join("\n"));
    LOG_INFO("ResultOverlayWindow: translated text copied to clipboard");
}

/**
 * @brief 另存原图为图片文件
 * @author chiangyang
 */
void ResultOverlayWindow::saveAsImage() {
    const QString defaultName = QString("QuickShot_Translate_%1.png")
                                    .arg(QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss"));

    TranslationManager *tm = TranslationManager::instance();
    QPixmap result = m_pixmap;
    // 过滤器与 SnipScreen/HistoryWindow 的保存对话框保持一致
    Utils::savePixmapToFile(
        this, [result]() -> QPixmap { return result; }, defaultName,
        tm->get("translate.saveAsImage", "Save as Image"),
        QStringLiteral("PNG(*.png);;JPEG(*.jpg *.jpeg);;BMP(*.bmp)"));

    LOG_INFO("ResultOverlayWindow: save dialog opened");
}

/**
 * @brief 按新的目标语言重新翻译当前原文
 * @param langCode 目标语言代码
 * @author chiangyang
 */
void ResultOverlayWindow::retranslateTo(const QString &langCode) {
    // OCR 结果形态尚未翻译过：这里只记录目标语言，等用户点"翻译"时再走隐私确认，
    // 避免切换语言绕过隐私提示直接发起网络请求
    if (m_texts.isEmpty() || !m_textView || !hasTranslation()) return;

    TranslateService *service = TranslateService::instance();
    // 丢弃上一次切换遗留的连接，避免多次切换后回调叠加
    disconnect(service, nullptr, this, nullptr);
    m_retranslating = true;
    m_textView->setPlainText(
        TranslationManager::instance()->get("translate.translating", "Translating..."));

    connect(service, &TranslateService::batchFinished, this,
            [this, service](const QStringList &translatedTexts) {
        if (!m_retranslating) return;
        m_retranslating = false;
        disconnect(service, nullptr, this, nullptr);
        m_translatedTexts = translatedTexts;
        updateTextContent();
    });
    connect(service, &TranslateService::failed, this,
            [this, service](TranslateEngine::TranslateError code, const QString &) {
        if (!m_retranslating) return;
        m_retranslating = false;
        disconnect(service, nullptr, this, nullptr);
        m_textView->setPlainText(TranslateService::errorMessage(code));
    });

    service->translateBatch(m_texts, QString(), langCode);
    LOG_INFO(QString("ResultOverlayWindow: retranslate to '%1' started").arg(langCode));
}
