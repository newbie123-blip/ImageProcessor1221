#include "mouseevent.h"

MouseEvent::MouseEvent(QWidget *parent)
    : QMainWindow(parent)
{
    setWindowTitle(QStringLiteral("測試滑鼠事件"));

    statusLabel = new QLabel(this);
    statusLabel->setText(QStringLiteral("指標位置"));
    statusLabel->setFixedWidth(100);

    MousePosLabel = new QLabel(this);
    MousePosLabel->setText(QStringLiteral(" "));
    MousePosLabel->setFixedWidth(100);

    statusBar()->addPermanentWidget(statusLabel);
    statusBar()->addPermanentWidget(MousePosLabel);

    setMouseTracking(true);
    resize(400, 300);
}

QString MouseEvent::formatPos(QMouseEvent *event) const
{
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    const int x = static_cast<int>(event->position().x());
    const int y = static_cast<int>(event->position().y());
#else
    const int x = event->x();
    const int y = event->y();
#endif
    return QStringLiteral("(%1, %2)").arg(x).arg(y);
}

void MouseEvent::mouseDoubleClickEvent(QMouseEvent *event)
{
    statusBar()->showMessage(QStringLiteral("雙擊:") + formatPos(event));
}

void MouseEvent::mouseMoveEvent(QMouseEvent *event)
{
    MousePosLabel->setText(formatPos(event));
}

void MouseEvent::mousePressEvent(QMouseEvent *event)
{
    const QString str = formatPos(event);

    if (event->button() == Qt::LeftButton) {
        statusBar()->showMessage(QStringLiteral("左鍵:") + str);
    } else if (event->button() == Qt::RightButton) {
        statusBar()->showMessage(QStringLiteral("右鍵:") + str);
    } else if (event->button() == Qt::MiddleButton) {
        statusBar()->showMessage(QStringLiteral("中鍵:") + str);
    }
}

void MouseEvent::mouseReleaseEvent(QMouseEvent *event)
{
    statusBar()->showMessage(QStringLiteral("釋放:") + formatPos(event));
}