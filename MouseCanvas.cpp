#include "mousecanvas.h"

#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QTextCursor>
#include <QVBoxLayout>
#include <QtMath>

namespace {
constexpr int kLeft = 20;
constexpr int kTop  = 10;
constexpr int kCell = 40;
}

MouseCanvas::MouseCanvas(QWidget *parent)
    : QWidget(parent), m_image(3, 2, QImage::Format_RGB32)
{
    const Qt::GlobalColor colors[2][3] = {
        {Qt::red,    Qt::green,   Qt::blue},
        {Qt::yellow, Qt::magenta, Qt::cyan}
    };
    for (int y = 0; y < 2; ++y)
        for (int x = 0; x < 3; ++x)
            m_image.setPixelColor(x, y, QColor(colors[y][x]));

    setFixedSize(200, 120);
    setMouseTracking(true);   // M1：不按鍵也能收到移動事件
}

void MouseCanvas::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.fillRect(rect(), Qt::white);
    // 預設最近鄰放大，每個像素剛好畫成 40x40
    p.drawImage(QRect(kLeft, kTop, m_image.width() * kCell, m_image.height() * kCell), m_image);
    p.setPen(Qt::gray);
    p.drawRect(rect().adjusted(0, 0, -1, -1));
}

void MouseCanvas::showPixel(const QPointF &pos)
{
    // 先判斷範圍（右界與下界不包含），再換算像素座標
    const QRectF area(kLeft, kTop, m_image.width() * kCell, m_image.height() * kCell);
    if (pos.x() < area.left() || pos.x() >= area.right()
        || pos.y() < area.top() || pos.y() >= area.bottom()) {
        emit statusChanged(QStringLiteral("影像外"));   // 整行覆蓋，舊的像素與 RGB 一併清除
        return;
    }

    const int col = qFloor((pos.x() - kLeft) / kCell);
    const int row = qFloor((pos.y() - kTop) / kCell);
    const QColor c = m_image.pixelColor(col, row);
    emit statusChanged(QStringLiteral("原圖 (%1,%2)　RGB (%3,%4,%5)")
                           .arg(col).arg(row)
                           .arg(c.red()).arg(c.green()).arg(c.blue()));
}

void MouseCanvas::writeLog(const QString &type, QMouseEvent *event)
{
    // buttons() 是事件發生當下仍按住的鍵；release 時左鍵已不在其中
    const bool held = event->buttons().testFlag(Qt::LeftButton);
    const QPoint p = event->position().toPoint();
    emit logged(type, QStringLiteral("%1　(%2,%3)　左鍵：%4")
                          .arg(type).arg(p.x()).arg(p.y())
                          .arg(held ? QStringLiteral("按住") : QStringLiteral("放開")));
}

void MouseCanvas::mousePressEvent(QMouseEvent *event)
{
    showPixel(event->position());
    if (event->button() == Qt::LeftButton) writeLog(QStringLiteral("press"), event);
}

void MouseCanvas::mouseMoveEvent(QMouseEvent *event)
{
    showPixel(event->position());
    if (event->buttons().testFlag(Qt::LeftButton)) writeLog(QStringLiteral("move"), event);
}

void MouseCanvas::mouseReleaseEvent(QMouseEvent *event)
{
    showPixel(event->position());
    if (event->button() == Qt::LeftButton) writeLog(QStringLiteral("release"), event);
}

void MouseCanvas::leaveEvent(QEvent *event)
{
    emit statusChanged(QStringLiteral("影像外"));   // M4：移出畫布
    QWidget::leaveEvent(event);
}

MouseTestWindow::MouseTestWindow(QWidget *parent)
    : QWidget(parent, Qt::Window)
{
    setWindowTitle(QStringLiteral("滑鼠測試畫布"));
    resize(360, 420);

    auto *canvas = new MouseCanvas(this);
    m_status = new QLabel(QStringLiteral("影像外"), this);
    m_log = new QPlainTextEdit(this);
    m_log->setReadOnly(true);
    auto *clear = new QPushButton(QStringLiteral("清除日誌"), this);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(20, 20, 20, 20);
    layout->addWidget(canvas, 0, Qt::AlignHCenter);
    layout->addWidget(m_status);
    layout->addWidget(m_log);
    layout->addWidget(clear);

    connect(canvas, &MouseCanvas::statusChanged, m_status, &QLabel::setText);
    connect(canvas, &MouseCanvas::logged, this, &MouseTestWindow::appendLog);
    connect(clear, &QPushButton::clicked, this, [this]() {
        m_log->clear();
        m_lastType.clear();
    });
}

void MouseTestWindow::appendLog(const QString &type, const QString &line)
{
    // 連續的 move 只保留最新一行，日誌才看得出 press → move → release
    if (type == QStringLiteral("move") && m_lastType == type) {
        QTextCursor cursor = m_log->textCursor();
        cursor.movePosition(QTextCursor::End);
        cursor.select(QTextCursor::BlockUnderCursor);
        cursor.removeSelectedText();
    }
    m_log->appendPlainText(line);
    m_lastType = type;
}
