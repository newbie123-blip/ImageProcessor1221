#include "imageprocessor.h"
#include "imagetransform.h"
#include "mousecanvas.h"
#include "histogramwindow.h"   // [新增]

#include <QMenuBar>
#include <QToolBar>
#include <QStatusBar>
#include <QFileDialog>
#include <QMessageBox>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGroupBox>
#include <QCloseEvent>
#include <QMouseEvent>
#include <QSettings>
#include <QFileInfo>
#include <QActionGroup>
#include <QTabBar>

ImageProcessor::ImageProcessor(QWidget *parent)
    : QMainWindow(parent)
{
    setWindowTitle(QStringLiteral("ImageProcessor - 多分頁影像編輯器"));
    resize(1100, 720);

    m_tabWidget = new QTabWidget(this);
    m_tabWidget->setTabsClosable(true);
    m_tabWidget->setMovable(true);
    m_tabWidget->setDocumentMode(true);
    setCentralWidget(m_tabWidget);

    connect(m_tabWidget, &QTabWidget::currentChanged, this, &ImageProcessor::onTabChanged);
    connect(m_tabWidget, &QTabWidget::tabCloseRequested, this, &ImageProcessor::onTabCloseRequested);

    setupControlDock();
    setupMenusAndToolbars();
    setupMouseStatusBar();
    restoreWindowLayoutState();
    updateCurrentTabUI();

    statusBar()->showMessage(QStringLiteral("就緒：請從「檔案 -> 開啟檔案」載入圖片（每次開啟皆會新增獨立分頁）"));
}

ImageProcessor::~ImageProcessor() = default;

void ImageProcessor::setupMouseStatusBar()
{
    m_mouseTitleLabel = new QLabel(QStringLiteral("指標位置"), this);
    m_mouseTitleLabel->setFixedWidth(72);

    m_mousePosLabel = new QLabel(QStringLiteral("(-, -)"), this);
    m_mousePosLabel->setFixedWidth(110);

    statusBar()->addPermanentWidget(m_mouseTitleLabel);
    statusBar()->addPermanentWidget(m_mousePosLabel);

    setMouseTracking(true);
    if (m_tabWidget) {
        installMouseTracker(m_tabWidget);
        installMouseTracker(m_tabWidget->tabBar());
    }
}

void ImageProcessor::installMouseTracker(QWidget *target)
{
    if (!target) {
        return;
    }
    target->setMouseTracking(true);
    target->installEventFilter(this);

    // 圖片分頁內層的 QScrollArea / QLabel 會蓋住分頁本身，也要一併追蹤
    const auto children = target->findChildren<QWidget *>();
    for (QWidget *child : children) {
        child->setMouseTracking(true);
        child->installEventFilter(this);
    }
}

bool ImageProcessor::eventFilter(QObject *watched, QEvent *event)
{
    auto *widget = qobject_cast<QWidget *>(watched);
    if (widget && event) {
        if (event->type() == QEvent::MouseMove) {
            auto *mouseEvent = static_cast<QMouseEvent *>(event);
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
            const QPointF pt = mouseEvent->position();
#else
            const QPointF pt = mouseEvent->localPos();
#endif
            const QPoint winPos = mapFromGlobal(widget->mapToGlobal(pt.toPoint()));
            if (m_mousePosLabel) {
                m_mousePosLabel->setText(
                    QStringLiteral("(%1, %2)").arg(winPos.x()).arg(winPos.y()));
            }
        } else if (event->type() == QEvent::MouseButtonPress) {
            auto *mouseEvent = static_cast<QMouseEvent *>(event);
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
            const QPointF pt = mouseEvent->position();
#else
            const QPointF pt = mouseEvent->localPos();
#endif
            const QPoint winPos = mapFromGlobal(widget->mapToGlobal(pt.toPoint()));
            const QString posText = QStringLiteral("(%1, %2)").arg(winPos.x()).arg(winPos.y());

            if (mouseEvent->button() == Qt::LeftButton) {
                statusBar()->showMessage(QStringLiteral("左鍵:") + posText, 1500);
            } else if (mouseEvent->button() == Qt::RightButton) {
                statusBar()->showMessage(QStringLiteral("右鍵:") + posText, 1500);
            } else if (mouseEvent->button() == Qt::MiddleButton) {
                statusBar()->showMessage(QStringLiteral("中鍵:") + posText, 1500);
            }
        }
    }
    return QMainWindow::eventFilter(watched, event);
}

void ImageProcessor::setupMenusAndToolbars()
{
    QMenu *fileMenu = menuBar()->addMenu(QStringLiteral("檔案(&F)"));

    m_actOpen = new QAction(QStringLiteral("開啟檔案(&O)..."), this);
    m_actOpen->setShortcut(QKeySequence::Open);
    connect(m_actOpen, &QAction::triggered, this, &ImageProcessor::onOpenFile);

    m_actInsert = new QAction(QStringLiteral("插入圖片至目前分頁(&I)..."), this);
    m_actInsert->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_I));
    connect(m_actInsert, &QAction::triggered, this, &ImageProcessor::onInsertImage);

    m_actSave = new QAction(QStringLiteral("存檔(&S)"), this);
    m_actSave->setShortcut(QKeySequence::Save);
    connect(m_actSave, &QAction::triggered, this, &ImageProcessor::onSaveFile);

    m_actSaveAs = new QAction(QStringLiteral("另存檔案(&A)..."), this);
    m_actSaveAs->setShortcut(QKeySequence::SaveAs);
    connect(m_actSaveAs, &QAction::triggered, this, &ImageProcessor::onSaveFileAs);

    m_actReload = new QAction(QStringLiteral("重新載入(&R)"), this);
    m_actReload->setShortcut(QKeySequence::Refresh);
    connect(m_actReload, &QAction::triggered, this, &ImageProcessor::onReloadFile);

    fileMenu->addAction(m_actOpen);
    fileMenu->addAction(m_actInsert);
    fileMenu->addSeparator();
    fileMenu->addAction(m_actSave);
    fileMenu->addAction(m_actSaveAs);
    fileMenu->addAction(m_actReload);

    QMenu *viewMenu = menuBar()->addMenu(QStringLiteral("轉換視窗(&V)"));
    auto *modeGroup = new QActionGroup(this);

    m_actViewIntegrated = new QAction(QStringLiteral("整合檢視（影像 + 操作控制項）"), this);
    m_actViewIntegrated->setCheckable(true);
    m_actViewIntegrated->setChecked(true);
    connect(m_actViewIntegrated, &QAction::triggered, this, &ImageProcessor::onSwitchToIntegratedView);

    m_actViewImageOnly = new QAction(QStringLiteral("純影像檢視（隱藏控制項專注看圖）"), this);
    m_actViewImageOnly->setCheckable(true);
    connect(m_actViewImageOnly, &QAction::triggered, this, &ImageProcessor::onSwitchToImageOnlyView);

    modeGroup->addAction(m_actViewIntegrated);
    modeGroup->addAction(m_actViewImageOnly);

    m_actFloatingControls = new QAction(QStringLiteral("將操作控制項分離為獨立視窗"), this);
    m_actFloatingControls->setCheckable(true);
    connect(m_actFloatingControls, &QAction::triggered, this, &ImageProcessor::onToggleFloatingControlWindow);

    viewMenu->addAction(m_actViewIntegrated);
    viewMenu->addAction(m_actViewImageOnly);
    viewMenu->addSeparator();
    viewMenu->addAction(m_actFloatingControls);

    // 縮放（只影響檢視）
    m_actZoomIn = new QAction(QStringLiteral("放大"), this);
    m_actZoomIn->setShortcuts({QKeySequence(Qt::CTRL | Qt::Key_Plus),
                               QKeySequence(Qt::CTRL | Qt::Key_Equal)});
    connect(m_actZoomIn, &QAction::triggered, this, &ImageProcessor::onZoomIn);

    m_actZoomOut = new QAction(QStringLiteral("縮小"), this);
    m_actZoomOut->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_Minus));
    connect(m_actZoomOut, &QAction::triggered, this, &ImageProcessor::onZoomOut);

    m_actZoomReset = new QAction(QStringLiteral("原始大小 100%"), this);
    m_actZoomReset->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_0));
    connect(m_actZoomReset, &QAction::triggered, this, &ImageProcessor::onZoomReset);

    viewMenu->addSeparator();
    viewMenu->addActions({m_actZoomIn, m_actZoomOut, m_actZoomReset});

    // [新增] 影像分析選單：直方圖
    QMenu *analysisMenu = menuBar()->addMenu(QStringLiteral("影像分析(&A)"));
    m_actHistogram = new QAction(QStringLiteral("直方圖(&H)..."), this);
    m_actHistogram->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_H));
    m_actHistogram->setStatusTip(QStringLiteral("顯示目前分頁來源影像的灰階直方圖"));
    connect(m_actHistogram, &QAction::triggered, this, &ImageProcessor::showHistogram);
    analysisMenu->addAction(m_actHistogram);

    // 滑鼠測試畫布（不需先開圖）
    analysisMenu->addAction(QStringLiteral("滑鼠測試畫布(&M)..."), this, [this]() {
        auto *win = new MouseTestWindow(this);
        win->setAttribute(Qt::WA_DeleteOnClose);
        win->show();
    });

    QToolBar *mainToolBar = addToolBar(QStringLiteral("主工具列"));
    mainToolBar->setObjectName(QStringLiteral("MainToolBar"));
    mainToolBar->setMovable(false);
    mainToolBar->addAction(m_actOpen);
    mainToolBar->addAction(m_actInsert);
    mainToolBar->addAction(m_actSave);
    mainToolBar->addAction(m_actSaveAs);
    mainToolBar->addAction(m_actReload);
    mainToolBar->addAction(m_actHistogram);   // [新增]
    mainToolBar->addSeparator();
    mainToolBar->addAction(m_actViewIntegrated);
    mainToolBar->addAction(m_actViewImageOnly);
    mainToolBar->addAction(m_actFloatingControls);
    mainToolBar->addSeparator();
    mainToolBar->addActions({m_actZoomIn, m_actZoomOut, m_actZoomReset});
}

void ImageProcessor::setupControlDock()
{
    m_controlDock = new QDockWidget(QStringLiteral("影像操作控制項"), this);
    m_controlDock->setObjectName(QStringLiteral("ImageControlDock"));
    m_controlDock->setAllowedAreas(Qt::LeftDockWidgetArea | Qt::RightDockWidgetArea);

    auto *panel = new QWidget(m_controlDock);
    auto *mainLayout = new QVBoxLayout(panel);
    mainLayout->setSpacing(12);

    auto *flipGroup = new QGroupBox(QStringLiteral("鏡面翻轉"), panel);
    auto *flipLayout = new QVBoxLayout(flipGroup);
    m_btnFlipH = new QPushButton(QStringLiteral("水平鏡面翻轉 (左右)"), flipGroup);
    m_btnFlipV = new QPushButton(QStringLiteral("垂直鏡面翻轉 (上下)"), flipGroup);
    m_btnFlipH->setCheckable(true);
    m_btnFlipV->setCheckable(true);
    flipLayout->addWidget(m_btnFlipH);
    flipLayout->addWidget(m_btnFlipV);

    connect(m_btnFlipH, &QPushButton::clicked, this, &ImageProcessor::onFlipHorizontal);
    connect(m_btnFlipV, &QPushButton::clicked, this, &ImageProcessor::onFlipVertical);

    auto *rotateGroup = new QGroupBox(QStringLiteral("旋轉角度調整"), panel);
    auto *rotateLayout = new QVBoxLayout(rotateGroup);

    m_angleSpin = new QDoubleSpinBox(rotateGroup);
    m_angleSpin->setRange(-180.0, 180.0);
    m_angleSpin->setSingleStep(1.0);
    m_angleSpin->setDecimals(1);
    m_angleSpin->setSuffix(QStringLiteral(" °"));

    m_angleSlider = new QSlider(Qt::Horizontal, rotateGroup);
    m_angleSlider->setRange(-1800, 1800);
    m_angleSlider->setValue(0);

    auto *quickRotLayout = new QHBoxLayout();
    m_btnRotLeft90 = new QPushButton(QStringLiteral("向左 90°"), rotateGroup);
    m_btnRotRight90 = new QPushButton(QStringLiteral("向右 90°"), rotateGroup);
    quickRotLayout->addWidget(m_btnRotLeft90);
    quickRotLayout->addWidget(m_btnRotRight90);

    m_btnReset = new QPushButton(QStringLiteral("重設翻轉與角度"), rotateGroup);

    rotateLayout->addWidget(new QLabel(QStringLiteral("自訂旋轉角度 (-180° ~ +180°)："), rotateGroup));
    rotateLayout->addWidget(m_angleSpin);
    rotateLayout->addWidget(m_angleSlider);
    rotateLayout->addLayout(quickRotLayout);
    rotateLayout->addWidget(m_btnReset);

    connect(m_angleSlider, &QSlider::valueChanged, this, &ImageProcessor::onAngleSliderChanged);
    connect(m_angleSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged),
            this, &ImageProcessor::onAngleSpinChanged);
    connect(m_btnRotLeft90, &QPushButton::clicked, this, &ImageProcessor::onRotateLeft90);
    connect(m_btnRotRight90, &QPushButton::clicked, this, &ImageProcessor::onRotateRight90);
    connect(m_btnReset, &QPushButton::clicked, this, &ImageProcessor::onResetTransform);

    auto *infoGroup = new QGroupBox(QStringLiteral("目前分頁資訊"), panel);
    auto *infoLayout = new QVBoxLayout(infoGroup);
    m_infoLabel = new QLabel(QStringLiteral("尚未開啟任何圖片"), infoGroup);
    m_infoLabel->setWordWrap(true);
    infoLayout->addWidget(m_infoLabel);

    mainLayout->addWidget(flipGroup);
    mainLayout->addWidget(rotateGroup);
    mainLayout->addWidget(infoGroup);
    mainLayout->addStretch();

    m_controlDock->setWidget(panel);
    addDockWidget(Qt::RightDockWidgetArea, m_controlDock);

    connect(m_controlDock, &QDockWidget::topLevelChanged, this, [this](bool topLevel) {
        m_actFloatingControls->setChecked(topLevel);
    });
    connect(m_controlDock, &QDockWidget::visibilityChanged, this, [this](bool visible) {
        if (visible) {
            m_actViewIntegrated->setChecked(true);
        } else {
            m_actViewImageOnly->setChecked(true);
        }
    });
}

void ImageProcessor::onOpenFile()
{
    const QStringList filePaths = QFileDialog::getOpenFileNames(
        this,
        QStringLiteral("開啟影像檔案（每個檔案將建立新分頁）"),
        QString(),
        QStringLiteral("影像檔案 (*.png *.jpg *.jpeg *.bmp *.gif *.webp);;所有檔案 (*.*)")
        );

    if (filePaths.isEmpty()) return;

    for (const QString &path : filePaths) {
        bool alreadyOpened = false;
        QString absTarget = QFileInfo(path).absoluteFilePath();
        for (int i = 0; i < m_tabWidget->count(); ++i) {
            auto *page = qobject_cast<ImageTransform *>(m_tabWidget->widget(i));
            if (page && page->filePath() == absTarget) {
                m_tabWidget->setCurrentIndex(i);
                alreadyOpened = true;
                break;
            }
        }
        if (alreadyOpened) continue;

        auto *newPage = new ImageTransform(m_tabWidget);
        QString errorMsg;
        if (!newPage->loadFromFile(path, &errorMsg)) {
            delete newPage;
            QMessageBox::warning(this,
                                 QStringLiteral("開啟檔案失敗（已保護現有分頁）"),
                                 errorMsg);
            continue;
        }

        installMouseTracker(newPage);

        int newIndex = m_tabWidget->addTab(newPage, newPage->displayTitle());
        m_tabWidget->setTabToolTip(newIndex, newPage->filePath());
        m_tabWidget->setCurrentIndex(newIndex);

        connect(newPage, &ImageTransform::stateChanged, this, [this, newPage]() {
            int idx = m_tabWidget->indexOf(newPage);
            if (idx != -1) {
                m_tabWidget->setTabText(idx, newPage->displayTitle());
                m_tabWidget->setTabToolTip(idx, newPage->filePath());
            }
            if (newPage == currentPage()) {
                updateCurrentTabUI();
            }
        });
    }

    updateCurrentTabUI();
}

void ImageProcessor::onInsertImage()
{
    ImageTransform *page = currentPage();
    if (!page) {
        QMessageBox::information(this,
                                 QStringLiteral("提示"),
                                 QStringLiteral("請先開啟一張底圖分頁，再執行「插入圖片」。"));
        return;
    }

    const QString filePath = QFileDialog::getOpenFileName(
        this,
        QStringLiteral("選擇要插入目前圖片的影像"),
        QString(),
        QStringLiteral("影像檔案 (*.png *.jpg *.jpeg *.bmp *.gif *.webp);;所有檔案 (*.*)")
        );
    if (filePath.isEmpty()) return;

    QString errorMsg;
    if (!page->insertOverlayImage(filePath, &errorMsg)) {
        QMessageBox::warning(this, QStringLiteral("插入圖片失敗"), errorMsg);
        return;
    }

    statusBar()->showMessage(QStringLiteral("已將圖片插入目前分頁（原磁碟檔案尚未被覆寫，需存檔才會寫入）"), 4000);
}

void ImageProcessor::onSaveFile()
{
    ImageTransform *page = currentPage();
    if (!page) return;

    if (page->filePath().isEmpty()) {
        onSaveFileAs();
        return;
    }

    QString errorMsg;
    if (!page->saveToFile(page->filePath(), &errorMsg)) {
        QMessageBox::critical(this, QStringLiteral("存檔失敗（原檔案已安全保留）"), errorMsg);
        return;
    }

    statusBar()->showMessage(QStringLiteral("已成功儲存：%1").arg(page->filePath()), 3000);
}

void ImageProcessor::onSaveFileAs()
{
    ImageTransform *page = currentPage();
    if (!page) return;

    const QString savePath = QFileDialog::getSaveFileName(
        this,
        QStringLiteral("另存影像檔案"),
        page->filePath().isEmpty() ? QStringLiteral("untitled.png") : page->filePath(),
        QStringLiteral("PNG 影像 (*.png);;JPEG 影像 (*.jpg *.jpeg);;BMP 影像 (*.bmp)")
        );
    if (savePath.isEmpty()) return;

    QString errorMsg;
    if (!page->saveToFile(savePath, &errorMsg)) {
        QMessageBox::critical(this, QStringLiteral("另存檔案失敗"), errorMsg);
        return;
    }

    statusBar()->showMessage(QStringLiteral("已另存新檔：%1").arg(savePath), 3000);
}

void ImageProcessor::onReloadFile()
{
    ImageTransform *page = currentPage();
    if (!page) return;

    if (page->isModified()) {
        auto ret = QMessageBox::question(
            this,
            QStringLiteral("確認重新載入"),
            QStringLiteral("目前分頁有尚未儲存的修改，重新載入將會放棄這些修改並恢復磁碟上的原始檔案，確定要繼續嗎？"),
            QMessageBox::Yes | QMessageBox::No,
            QMessageBox::No
            );
        if (ret != QMessageBox::Yes) return;
    }

    QString errorMsg;
    if (!page->reloadFromDisk(&errorMsg)) {
        QMessageBox::warning(this, QStringLiteral("重新載入失敗（保留目前畫面狀態）"), errorMsg);
        return;
    }

    statusBar()->showMessage(QStringLiteral("已從磁碟重新載入原始檔案"), 3000);
}

void ImageProcessor::onTabChanged(int)
{
    updateCurrentTabUI();
}

void ImageProcessor::onTabCloseRequested(int index)
{
    if (!maybeSaveTab(index)) return;

    QWidget *w = m_tabWidget->widget(index);
    m_tabWidget->removeTab(index);
    delete w;
    updateCurrentTabUI();
}

void ImageProcessor::updateCurrentTabUI()
{
    ImageTransform *page = currentPage();
    bool hasPage = (page != nullptr);

    m_actInsert->setEnabled(hasPage);
    m_actSave->setEnabled(hasPage);
    m_actSaveAs->setEnabled(hasPage);
    m_actReload->setEnabled(hasPage && !page->filePath().isEmpty());
    m_actZoomIn->setEnabled(hasPage);
    m_actZoomOut->setEnabled(hasPage);
    m_actZoomReset->setEnabled(hasPage);
    m_actHistogram->setEnabled(hasPage);   // [新增] 未開圖時停用

    m_btnFlipH->setEnabled(hasPage);
    m_btnFlipV->setEnabled(hasPage);
    m_angleSlider->setEnabled(hasPage);
    m_angleSpin->setEnabled(hasPage);
    m_btnRotLeft90->setEnabled(hasPage);
    m_btnRotRight90->setEnabled(hasPage);
    m_btnReset->setEnabled(hasPage);

    if (!hasPage) {
        m_btnFlipH->setChecked(false);
        m_btnFlipV->setChecked(false);
        m_angleSlider->blockSignals(true);
        m_angleSpin->blockSignals(true);
        m_angleSlider->setValue(0);
        m_angleSpin->setValue(0.0);
        m_angleSlider->blockSignals(false);
        m_angleSpin->blockSignals(false);
        m_infoLabel->setText(QStringLiteral("尚未開啟任何圖片"));
        refreshHistogram();   // [新增] 沒有分頁時關閉直方圖視窗
        return;
    }

    m_btnFlipH->setChecked(page->isHorizontalFlipped());
    m_btnFlipV->setChecked(page->isVerticalFlipped());

    m_angleSlider->blockSignals(true);
    m_angleSpin->blockSignals(true);
    m_angleSpin->setValue(page->rotationAngle());
    m_angleSlider->setValue(qRound(page->rotationAngle() * 10.0));
    m_angleSlider->blockSignals(false);
    m_angleSpin->blockSignals(false);

    m_infoLabel->setText(
        QStringLiteral("檔案：%1\n尺寸：%2 x %3\n水平鏡像：%4\n垂直鏡像：%5\n旋轉角度：%6°\n顯示比例：%7%")
            .arg(QFileInfo(page->filePath()).fileName())
            .arg(page->imageSize().width())
            .arg(page->imageSize().height())
            .arg(page->isHorizontalFlipped() ? QStringLiteral("是") : QStringLiteral("否"))
            .arg(page->isVerticalFlipped() ? QStringLiteral("是") : QStringLiteral("否"))
            .arg(page->rotationAngle(), 0, 'f', 1)
            .arg(qRound(page->zoomFactor() * 100))
        );

    refreshHistogram();   // [新增] 切換分頁或來源影像改變時刷新
}

void ImageProcessor::onFlipHorizontal()
{
    if (auto *page = currentPage()) page->toggleHorizontalFlip();
}

void ImageProcessor::onFlipVertical()
{
    if (auto *page = currentPage()) page->toggleVerticalFlip();
}

void ImageProcessor::onAngleSliderChanged(int value)
{
    double deg = value / 10.0;
    m_angleSpin->blockSignals(true);
    m_angleSpin->setValue(deg);
    m_angleSpin->blockSignals(false);

    if (auto *page = currentPage()) {
        page->setRotationAngle(deg);
    }
}

void ImageProcessor::onAngleSpinChanged(double value)
{
    m_angleSlider->blockSignals(true);
    m_angleSlider->setValue(qRound(value * 10.0));
    m_angleSlider->blockSignals(false);

    if (auto *page = currentPage()) {
        page->setRotationAngle(value);
    }
}

void ImageProcessor::onRotateLeft90()
{
    if (auto *page = currentPage()) {
        double next = page->rotationAngle() - 90.0;
        if (next < -180.0) next += 360.0;
        page->setRotationAngle(next);
    }
}

void ImageProcessor::onRotateRight90()
{
    if (auto *page = currentPage()) {
        double next = page->rotationAngle() + 90.0;
        if (next > 180.0) next -= 360.0;
        page->setRotationAngle(next);
    }
}

void ImageProcessor::onResetTransform()
{
    if (auto *page = currentPage()) {
        page->resetTransform();
    }
}

void ImageProcessor::onZoomIn()
{
    if (auto *page = currentPage()) page->zoomIn();
}

void ImageProcessor::onZoomOut()
{
    if (auto *page = currentPage()) page->zoomOut();
}

void ImageProcessor::onZoomReset()
{
    if (auto *page = currentPage()) page->setZoom(1.0);
}

void ImageProcessor::onSwitchToIntegratedView()
{
    m_controlDock->show();
    m_controlDock->raise();
}

void ImageProcessor::onSwitchToImageOnlyView()
{
    m_controlDock->hide();
}

void ImageProcessor::onToggleFloatingControlWindow(bool floating)
{
    m_controlDock->show();
    m_controlDock->setFloating(floating);
    if (floating) {
        m_controlDock->resize(280, 420);
        m_controlDock->activateWindow();
    }
}

// [新增] 觸發入口：空圖檢查 -> 重用視窗 -> 統計並繪圖 -> 顯示
void ImageProcessor::showHistogram()
{
    ImageTransform *page = currentPage();
    if (!page || page->sourceImage().isNull()) {
        QMessageBox::information(this,
                                 QStringLiteral("提示"),
                                 QStringLiteral("請先開啟一張圖片，再顯示直方圖。"));
        return;
    }

    if (!m_histWindow) {
        m_histWindow = new HistogramWindow(this);
    }

    refreshHistogram(true);
    m_histWindow->show();
    m_histWindow->raise();
    m_histWindow->activateWindow();
}

// [新增] 只在「視窗已顯示」且「分頁或來源影像改變」時重算；
// 單純翻轉、旋轉不會改到 m_baseImage，所以不會重算，直方圖也維持原來源的結果。
void ImageProcessor::refreshHistogram(bool force)
{
    if (!m_histWindow) return;

    ImageTransform *page = currentPage();
    if (!page || page->sourceImage().isNull()) {
        m_histWindow->hide();
        m_histPage = nullptr;
        m_histKey = 0;
        return;
    }

    if (!force && !m_histWindow->isVisible()) return;

    const qint64 key = page->sourceImage().cacheKey();
    if (!force && m_histPage == page && m_histKey == key) return;

    m_histWindow->setImage(page->sourceImage(), QFileInfo(page->filePath()).fileName());
    m_histPage = page;
    m_histKey = key;
}

ImageTransform *ImageProcessor::currentPage() const
{
    return qobject_cast<ImageTransform *>(m_tabWidget->currentWidget());
}

bool ImageProcessor::maybeSaveTab(int index)
{
    auto *page = qobject_cast<ImageTransform *>(m_tabWidget->widget(index));
    if (!page || !page->isModified()) return true;

    m_tabWidget->setCurrentIndex(index);
    auto ret = QMessageBox::warning(
        this,
        QStringLiteral("未儲存的變更"),
        QStringLiteral("分頁「%1」已修改但尚未存檔（磁碟上的原檔案仍保持原樣）。\n關閉前是否要儲存變更？")
            .arg(QFileInfo(page->filePath()).fileName()),
        QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel,
        QMessageBox::Save
        );

    if (ret == QMessageBox::Save) {
        onSaveFile();
        return !page->isModified();
    }
    return (ret == QMessageBox::Discard);
}

void ImageProcessor::saveWindowLayoutState()
{
    QSettings settings;
    settings.setValue(QStringLiteral("window/geometry"), saveGeometry());
    settings.setValue(QStringLiteral("window/state"), saveState());

    QStringList openFiles;
    for (int i = 0; i < m_tabWidget->count(); ++i) {
        auto *page = qobject_cast<ImageTransform *>(m_tabWidget->widget(i));
        if (page && !page->filePath().isEmpty()) {
            openFiles << page->filePath();
        }
    }
    settings.setValue(QStringLiteral("session/openFiles"), openFiles);
}

void ImageProcessor::restoreWindowLayoutState()
{
    QSettings settings;
    if (settings.contains(QStringLiteral("window/geometry"))) {
        restoreGeometry(settings.value(QStringLiteral("window/geometry")).toByteArray());
    }
    if (settings.contains(QStringLiteral("window/state"))) {
        restoreState(settings.value(QStringLiteral("window/state")).toByteArray());
    }

    const QStringList lastFiles = settings.value(QStringLiteral("session/openFiles")).toStringList();
    for (const QString &path : lastFiles) {
        if (!QFileInfo::exists(path)) continue;
        auto *page = new ImageTransform(m_tabWidget);
        if (page->loadFromFile(path)) {
            installMouseTracker(page);
            int idx = m_tabWidget->addTab(page, page->displayTitle());
            m_tabWidget->setTabToolTip(idx, page->filePath());
            connect(page, &ImageTransform::stateChanged, this, [this, page]() {
                int i = m_tabWidget->indexOf(page);
                if (i != -1) {
                    m_tabWidget->setTabText(i, page->displayTitle());
                }
                if (page == currentPage()) {
                    updateCurrentTabUI();
                }
            });
        } else {
            delete page;
        }
    }
}

void ImageProcessor::closeEvent(QCloseEvent *event)
{
    for (int i = 0; i < m_tabWidget->count(); ++i) {
        if (!maybeSaveTab(i)) {
            event->ignore();
            return;
        }
    }
    saveWindowLayoutState();
    event->accept();
}