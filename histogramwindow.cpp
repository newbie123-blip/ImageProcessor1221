#include "histogramwindow.h"

#include <QLabel>
#include <QVBoxLayout>
#include <QPainter>
#include <QPixmap>
#include <QFont>
#include <QColor>
#include <QRgb>
#include <algorithm>

namespace {
// 圖表版面（單位：像素）。每個 bin 固定 2 px 寬，256 個 bin 共 512 px。
constexpr int kBarWidth   = 2;
constexpr int kPlotWidth  = 256 * kBarWidth;
constexpr int kPlotHeight = 260;
constexpr int kMarginL    = 64;     // 留給 Y 軸數字與「像素數」
constexpr int kMarginR    = 20;
constexpr int kMarginT    = 28;
constexpr int kMarginB    = 52;     // 留給 X 軸數字與「灰階值」
}

HistogramWindow::HistogramWindow(QWidget *parent)
    : QWidget(parent, Qt::Window)
{
    setWindowTitle(QStringLiteral("直方圖"));

    m_chartLabel = new QLabel(this);
    m_chartLabel->setAlignment(Qt::AlignCenter);

    m_infoLabel = new QLabel(this);
    m_infoLabel->setAlignment(Qt::AlignCenter);

    auto *layout = new QVBoxLayout(this);
    layout->addWidget(m_chartLabel);
    layout->addWidget(m_infoLabel);
    layout->setSizeConstraint(QLayout::SetFixedSize);
}

// ---------------------------------------------------------------- 計數

HistogramWindow::Bins HistogramWindow::calcHist(const QImage &source)
{
    Bins bins{};                            // 值初始化：256 個 0

    if (source.isNull()) {
        return bins;
    }

    // 轉成 ARGB32（非預乘），讓 scanLine() 可直接當 QRgb 讀取；
    // 已經是 ARGB32 時不會複製像素資料。來源影像本身不會被修改。
    const QImage img = source.convertToFormat(QImage::Format_ARGB32);

    for (int y = 0; y < img.height(); ++y) {
        const QRgb *line = reinterpret_cast<const QRgb *>(img.constScanLine(y));
        for (int x = 0; x < img.width(); ++x) {
            ++bins[qGray(line[x])];         // qGray() 回傳值一定在 0..255
        }
    }
    return bins;
}

// ---------------------------------------------------------------- 繪圖

QImage HistogramWindow::drawHistogram(const Bins &bins)
{
    const int imgW = kMarginL + kPlotWidth + kMarginR;
    const int imgH = kMarginT + kPlotHeight + kMarginB;
    const int baseline = kMarginT + kPlotHeight;        // 柱子底線的 y 座標

    QImage chart(imgW, imgH, QImage::Format_RGB32);
    chart.fill(Qt::white);

    QPainter p(&chart);
    QFont font = p.font();
    font.setPixelSize(12);
    p.setFont(font);

    const int maxCount = *std::max_element(bins.begin(), bins.end());

    // 1) 柱子：maxCount 為 0 時（空圖）不畫柱，避免除以 0
    if (maxCount > 0) {
        const QColor barColor(0x0b, 0x7f, 0x72);
        for (int g = 0; g < 256; ++g) {
            if (bins[g] == 0) continue;                 // 跳過空 bin

            // 用浮點數換算柱高；非零 bin 至少 1 px，避免次數很小時看不見
            const int barHeight = qMax(1, qRound(double(kPlotHeight) * bins[g] / maxCount));
            const int yTop = baseline - barHeight;      // 一定落在 kMarginT 之後
            p.fillRect(kMarginL + g * kBarWidth, yTop, kBarWidth, barHeight, barColor);
        }
    }

    // 2) 座標軸
    p.setPen(QColor(0x33, 0x44, 0x55));
    p.drawLine(kMarginL - 1, kMarginT, kMarginL - 1, baseline);                       // Y 軸
    p.drawLine(kMarginL - 1, baseline, kMarginL + kPlotWidth, baseline);              // X 軸

    // 3) X 軸刻度：0 / 64 / 128 / 192 / 255
    const int ticks[] = {0, 64, 128, 192, 255};
    for (int g : ticks) {
        const int cx = kMarginL + g * kBarWidth + kBarWidth / 2;
        p.drawLine(cx, baseline, cx, baseline + 4);
        p.drawText(QRect(cx - 20, baseline + 6, 40, 16), Qt::AlignCenter, QString::number(g));
    }
    p.drawText(QRect(kMarginL, baseline + 26, kPlotWidth, 18), Qt::AlignRight | Qt::AlignVCenter,
               QStringLiteral("灰階值"));

    // 4) Y 軸刻度：0 與最高次數
    p.drawText(QRect(0, baseline - 8, kMarginL - 6, 16), Qt::AlignRight | Qt::AlignVCenter, QStringLiteral("0"));
    if (maxCount > 0) {
        p.drawLine(kMarginL - 5, kMarginT, kMarginL - 1, kMarginT);
        p.drawText(QRect(0, kMarginT - 8, kMarginL - 8, 16), Qt::AlignRight | Qt::AlignVCenter,
                   QString::number(maxCount));
    }
    p.drawText(QRect(4, 4, 120, 18), Qt::AlignLeft | Qt::AlignVCenter, QStringLiteral("像素數"));

    p.end();
    return chart;
}

// ---------------------------------------------------------------- 接線

void HistogramWindow::setImage(const QImage &source, const QString &name)
{
    const Bins bins = calcHist(source);
    m_chartLabel->setPixmap(QPixmap::fromImage(drawHistogram(bins)));

    // 驗收資訊：bin 總和必須等於影像像素數
    qint64 total = 0;
    for (int c : bins) total += c;
    const qint64 pixels = static_cast<qint64>(source.width()) * source.height();

    const auto top = std::max_element(bins.begin(), bins.end());
    m_infoLabel->setText(
        QStringLiteral("%1　像素數：%2　bin 總和：%3　最高柱：灰階 %4（%5 個）")
            .arg(name.isEmpty() ? QStringLiteral("未命名圖片") : name)
            .arg(pixels)
            .arg(total)
            .arg(static_cast<int>(top - bins.begin()))
            .arg(*top));

    setWindowTitle(QStringLiteral("直方圖 - %1").arg(name.isEmpty() ? QStringLiteral("未命名圖片") : name));
}
