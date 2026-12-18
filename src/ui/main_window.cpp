#include "main_window.hpp"

#include <QAbstractItemView>
#include <QApplication>
#include <QColor>
#include <QDateTime>
#include <QDialog>
#include <QFont>
#include <QFormLayout>
#include <QFrame>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLinearGradient>
#include <QListWidget>
#include <QListWidgetItem>
#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <QPushButton>
#include <QTableWidgetItem>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <sstream>

namespace qm::ui {

namespace {

QString formatRuNumber(double value) {
    const int decimals = value < 1.0 ? 6 : 2;
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(decimals) << value;
    const std::string raw = oss.str();

    const auto dotPos = raw.find('.');
    const std::string intPart = dotPos == std::string::npos ? raw : raw.substr(0, dotPos);
    const std::string fracPart = dotPos == std::string::npos ? "" : raw.substr(dotPos + 1);

    std::string grouped;
    int count = 0;
    for (int i = static_cast<int>(intPart.size()) - 1; i >= 0; --i) {
        if (count > 0 && count % 3 == 0 && intPart[static_cast<size_t>(i)] != '-') {
            grouped.push_back(' ');
        }
        grouped.push_back(intPart[static_cast<size_t>(i)]);
        ++count;
    }
    std::reverse(grouped.begin(), grouped.end());

    if (fracPart.empty()) {
        return QString::fromStdString(grouped);
    }
    return QString::fromStdString(grouped + "," + fracPart);
}

QString formatSignedPercent(double deltaPct) {
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(2) << std::abs(deltaPct);
    std::string num = oss.str();
    std::replace(num.begin(), num.end(), '.', ',');
    const char sign = deltaPct >= 0.0 ? '+' : '-';
    return QString("%1%2 %").arg(sign).arg(QString::fromStdString(num));
}

class AuthDialog final : public QDialog {
public:
    explicit AuthDialog(IQuoteBackend& backend, QWidget* parent = nullptr)
        : QDialog(parent), backend_(backend) {
        setWindowTitle("Price Alert — Вход");
        setMinimumWidth(340);
        setStyleSheet(
            "QDialog { background-color: #131722; color: #E6EAF2; }"
            "QLabel { color: #CBD5E1; font-size: 13px; }"
            "QLineEdit { background-color: #0D111A; border: 1px solid #263042; border-radius: 6px; "
            "padding: 8px 10px; color: #F8FAFC; font-size: 13px; }"
            "QPushButton { background-color: #3B82F6; color: #FFFFFF; border: none; border-radius: 6px; "
            "padding: 8px 14px; font-weight: 600; }"
            "QPushButton:hover { background-color: #2563EB; }"
            "QPushButton#secondaryBtn { background-color: #1E2534; color: #CBD5E1; border: 1px solid #2D374B; }");

        auto* layout = new QVBoxLayout(this);
        layout->setContentsMargins(20, 20, 20, 20);
        layout->setSpacing(12);

        auto* title = new QLabel("Price Alert", this);
        title->setStyleSheet("font-size: 18px; font-weight: 700; color: #F8FAFC;");
        layout->addWidget(title);

        auto* form = new QFormLayout();
        userEdit_ = new QLineEdit(this);
        userEdit_->setPlaceholderText("Имя пользователя (например, demo)");
        passEdit_ = new QLineEdit(this);
        passEdit_->setPlaceholderText("Пароль");
        passEdit_->setEchoMode(QLineEdit::Password);
        form->addRow("Логин:", userEdit_);
        form->addRow("Пароль:", passEdit_);
        layout->addLayout(form);

        errorLabel_ = new QLabel(this);
        errorLabel_->setStyleSheet("color: #F87171; font-size: 12px;");
        errorLabel_->hide();
        layout->addWidget(errorLabel_);

        auto* btnRow = new QHBoxLayout();
        auto* loginBtn = new QPushButton("Войти", this);
        auto* regBtn = new QPushButton("Регистрация", this);
        regBtn->setObjectName("secondaryBtn");
        btnRow->addWidget(loginBtn);
        btnRow->addWidget(regBtn);
        layout->addLayout(btnRow);

        connect(loginBtn, &QPushButton::clicked, this, [this]() {
            std::string err;
            if (backend_.login(userEdit_->text().trimmed().toStdString(),
                               passEdit_->text().toStdString(),
                               err)) {
                accept();
            } else {
                errorLabel_->setText(QString::fromStdString(err));
                errorLabel_->show();
            }
        });

        connect(regBtn, &QPushButton::clicked, this, [this]() {
            std::string err;
            if (backend_.registerUser(userEdit_->text().trimmed().toStdString(),
                                      passEdit_->text().toStdString(),
                                      err)) {
                accept();
            } else {
                errorLabel_->setText(QString::fromStdString(err));
                errorLabel_->show();
            }
        });
    }

private:
    IQuoteBackend& backend_;
    QLineEdit* userEdit_ = nullptr;
    QLineEdit* passEdit_ = nullptr;
    QLabel* errorLabel_ = nullptr;
};

}  // namespace

PriceChartWidget::PriceChartWidget(QWidget* parent) : QWidget(parent) {
    setMinimumHeight(210);
}

void PriceChartWidget::setSeries(const std::string& symbol,
                                 const std::vector<PricePoint>& points,
                                 std::optional<double> targetPrice) {
    symbol_ = symbol;
    points_ = points;
    targetPrice_ = targetPrice;
    update();
}

void PriceChartWidget::paintEvent(QPaintEvent* /*event*/) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    const QRectF bounds = rect();
    p.fillRect(bounds, QColor("#11151E"));

    const double leftPad = 14.0;
    const double rightPad = 78.0;
    const double topPad = 14.0;
    const double bottomPad = 28.0;
    const QRectF plot(leftPad, topPad,
                      std::max(10.0, bounds.width() - leftPad - rightPad),
                      std::max(10.0, bounds.height() - topPad - bottomPad));

    if (points_.empty() && !targetPrice_.has_value()) {
        p.setPen(QColor("#64748B"));
        p.drawText(plot, Qt::AlignCenter, "Ожидание котировок для построения графика...");
        return;
    }

    double minVal = targetPrice_.value_or(points_.front().price);
    double maxVal = minVal;
    for (const auto& pt : points_) {
        minVal = std::min(minVal, pt.price);
        maxVal = std::max(maxVal, pt.price);
    }
    if (std::abs(maxVal - minVal) < 1e-9) {
        const double pad = std::max(std::abs(maxVal) * 0.005, 1.0);
        minVal -= pad;
        maxVal += pad;
    } else {
        const double pad = (maxVal - minVal) * 0.14;
        minVal -= pad;
        maxVal += pad;
    }

    auto yForPrice = [&](double price) -> double {
        const double ratio = (price - minVal) / (maxVal - minVal);
        return plot.bottom() - ratio * plot.height();
    };

    QFont axisFont = p.font();
    axisFont.setPointSize(10);
    p.setFont(axisFont);

    constexpr int kGridLines = 4;
    for (int i = 0; i < kGridLines; ++i) {
        const double t = static_cast<double>(i) / static_cast<double>(kGridLines - 1);
        const double val = maxVal - t * (maxVal - minVal);
        const double y = plot.top() + t * plot.height();

        p.setPen(QPen(QColor("#1E2636"), 1.0));
        p.drawLine(QPointF(plot.left(), y), QPointF(plot.right(), y));

        p.setPen(QColor("#64748B"));
        const QRectF labelRect(plot.right() + 8.0, y - 9.0, rightPad - 12.0, 18.0);
        p.drawText(labelRect, Qt::AlignLeft | Qt::AlignVCenter, formatRuNumber(val));
    }

    if (targetPrice_.has_value()) {
        const double targetY = yForPrice(*targetPrice_);
        QPen targetPen(QColor("#EF4444"), 1.6, Qt::DashLine);
        p.setPen(targetPen);
        p.drawLine(QPointF(plot.left(), targetY), QPointF(plot.right(), targetY));
    }

    if (!points_.empty()) {
        QPainterPath linePath;
        QPainterPath areaPath;

        const size_t n = points_.size();
        for (size_t i = 0; i < n; ++i) {
            const double x = n == 1
                                 ? plot.center().x()
                                 : plot.left() + (static_cast<double>(i) / static_cast<double>(n - 1)) * plot.width();
            const double y = yForPrice(points_[i].price);
            if (i == 0) {
                linePath.moveTo(x, y);
                areaPath.moveTo(x, plot.bottom());
                areaPath.lineTo(x, y);
            } else {
                linePath.lineTo(x, y);
                areaPath.lineTo(x, y);
            }
        }

        const double lastX = n == 1 ? plot.center().x() : plot.right();
        const double lastY = yForPrice(points_.back().price);
        areaPath.lineTo(lastX, plot.bottom());
        areaPath.closeSubpath();

        QLinearGradient grad(plot.topLeft(), plot.bottomLeft());
        grad.setColorAt(0.0, QColor(59, 130, 246, 75));
        grad.setColorAt(1.0, QColor(59, 130, 246, 5));
        p.fillPath(areaPath, grad);

        p.setPen(QPen(QColor("#3B82F6"), 2.2));
        p.drawPath(linePath);

        p.setBrush(QColor("#FFFFFF"));
        p.setPen(QPen(QColor("#3B82F6"), 2.0));
        p.drawEllipse(QPointF(lastX, lastY), 4.0, 4.0);

        const QRectF pillRect(plot.right() + 6.0, lastY - 11.0, rightPad - 10.0, 22.0);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor("#2563EB"));
        p.drawRoundedRect(pillRect, 4.0, 4.0);

        p.setPen(QColor("#FFFFFF"));
        QFont boldFont = p.font();
        boldFont.setBold(true);
        p.setFont(boldFont);
        p.drawText(pillRect, Qt::AlignCenter, formatRuNumber(points_.back().price));
        p.setFont(axisFont);

        p.setPen(QColor("#64748B"));
        const int ticks = std::min<int>(4, static_cast<int>(n));
        for (int t = 0; t < ticks; ++t) {
            const size_t idx = ticks == 1
                                   ? 0
                                   : static_cast<size_t>(std::round(
                                         (static_cast<double>(t) / static_cast<double>(ticks - 1)) *
                                         static_cast<double>(n - 1)));
            const double x = n == 1
                                 ? plot.center().x()
                                 : plot.left() + (static_cast<double>(idx) / static_cast<double>(n - 1)) * plot.width();
            const QString timeStr =
                QDateTime::fromMSecsSinceEpoch(static_cast<qint64>(points_[idx].timestampMs))
                    .toString("HH:mm:ss");
            p.drawText(QRectF(x - 32.0, plot.bottom() + 6.0, 64.0, 18.0), Qt::AlignCenter, timeStr);
        }
    }
}

MainWindow::MainWindow(IQuoteBackend& backend, QWidget* parent)
    : QMainWindow(parent), backend_(backend) {
    setupUi();
    applyDarkTheme();
    refreshAll();

    pollTimer_ = new QTimer(this);
    connect(pollTimer_, &QTimer::timeout, this, &MainWindow::onPollTimer);
    pollTimer_->start(1000);

    toastTimer_ = new QTimer(this);
    toastTimer_->setSingleShot(true);
    connect(toastTimer_, &QTimer::timeout, this, [this]() {
        if (toastFrame_) {
            toastFrame_->hide();
        }
    });
}

void MainWindow::setupUi() {
    setWindowTitle("Price Alert");
    resize(1040, 740);

    auto* central = new QWidget(this);
    setCentralWidget(central);

    auto* root = new QVBoxLayout(central);
    root->setContentsMargins(16, 14, 16, 16);
    root->setSpacing(12);

    auto* headerLayout = new QHBoxLayout();
    auto* appIcon = new QLabel(this);
    appIcon->setFixedSize(22, 22);
    appIcon->setStyleSheet("background-color: #3B82F6; border-radius: 5px;");

    auto* titleLabel = new QLabel("Price Alert", this);
    titleLabel->setStyleSheet("font-size: 18px; font-weight: 700; color: #F8FAFC;");

    userLabel_ = new QLabel(QString::fromStdString(backend_.currentUsername()), this);
    userLabel_->setStyleSheet("font-size: 13px; color: #94A3B8; margin-right: 6px;");

    logoutBtn_ = new QPushButton("Выйти", this);
    logoutBtn_->setObjectName("secondaryBtn");
    logoutBtn_->setCursor(Qt::PointingHandCursor);

    headerLayout->addWidget(appIcon);
    headerLayout->addSpacing(8);
    headerLayout->addWidget(titleLabel);
    headerLayout->addStretch();
    headerLayout->addWidget(userLabel_);
    headerLayout->addWidget(logoutBtn_);
    root->addLayout(headerLayout);

    auto* controlCard = new QFrame(this);
    controlCard->setObjectName("cardFrame");
    auto* controlLayout = new QHBoxLayout(controlCard);
    controlLayout->setContentsMargins(12, 10, 12, 10);
    controlLayout->setSpacing(10);

    tickerInput_ = new QLineEdit(controlCard);
    tickerInput_->setPlaceholderText("Тикер, например BTCUSDT");
    tickerInput_->setFixedWidth(185);

    targetInput_ = new QLineEdit(controlCard);
    targetInput_->setPlaceholderText("Целевая цена");
    targetInput_->setFixedWidth(135);

    addBtn_ = new QPushButton("Добавить", controlCard);
    addBtn_->setObjectName("primaryBtn");
    addBtn_->setCursor(Qt::PointingHandCursor);

    statusLabel_ = new QLabel(controlCard);
    statusLabel_->setStyleSheet("color: #34D399; font-size: 13px; font-weight: 500;");

    deleteBtn_ = new QPushButton("Удалить выбранный", controlCard);
    deleteBtn_->setObjectName("secondaryBtn");
    deleteBtn_->setCursor(Qt::PointingHandCursor);

    controlLayout->addWidget(tickerInput_);
    controlLayout->addWidget(targetInput_);
    controlLayout->addWidget(addBtn_);
    controlLayout->addSpacing(4);
    controlLayout->addWidget(statusLabel_);
    controlLayout->addStretch();
    controlLayout->addWidget(deleteBtn_);
    root->addWidget(controlCard);

    auto* tableCard = new QFrame(this);
    tableCard->setObjectName("cardFrame");
    auto* tableLayout = new QVBoxLayout(tableCard);
    tableLayout->setContentsMargins(0, 4, 0, 4);

    table_ = new QTableWidget(0, 5, tableCard);
    table_->setHorizontalHeaderLabels({"Тикер", "Цель", "Цена", "Δ до цели", "Активен"});
    table_->verticalHeader()->setVisible(false);
    table_->setSelectionBehavior(QAbstractItemView::SelectRows);
    table_->setSelectionMode(QAbstractItemView::SingleSelection);
    table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table_->setShowGrid(false);
    table_->setFocusPolicy(Qt::NoFocus);
    table_->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    table_->setMinimumHeight(235);
    tableLayout->addWidget(table_);
    root->addWidget(tableCard);

    auto* bottomLayout = new QHBoxLayout();
    bottomLayout->setSpacing(12);

    auto* chartCard = new QFrame(this);
    chartCard->setObjectName("cardFrame");
    auto* chartCardLayout = new QVBoxLayout(chartCard);
    chartCardLayout->setContentsMargins(14, 12, 14, 10);
    chartCardLayout->setSpacing(6);

    auto* chartHeader = new QHBoxLayout();
    chartSymbolLabel_ = new QLabel("BTCUSDT", chartCard);
    chartSymbolLabel_->setStyleSheet("font-size: 15px; font-weight: 700; color: #F8FAFC;");

    auto* legendPrice = new QLabel("— Цена", chartCard);
    legendPrice->setStyleSheet("color: #60A5FA; font-size: 12px; font-weight: 600;");
    auto* legendTarget = new QLabel("--- Цель", chartCard);
    legendTarget->setStyleSheet("color: #F87171; font-size: 12px; font-weight: 600;");

    chartHeader->addWidget(chartSymbolLabel_);
    chartHeader->addStretch();
    chartHeader->addWidget(legendPrice);
    chartHeader->addSpacing(12);
    chartHeader->addWidget(legendTarget);
    chartCardLayout->addLayout(chartHeader);

    chartWidget_ = new PriceChartWidget(chartCard);
    chartCardLayout->addWidget(chartWidget_, 1);

    auto* rightCard = new QFrame(this);
    rightCard->setObjectName("cardFrame");
    rightCard->setFixedWidth(310);
    auto* rightLayout = new QVBoxLayout(rightCard);
    rightLayout->setContentsMargins(14, 12, 14, 12);
    rightLayout->setSpacing(8);

    auto* logTitle = new QLabel("Журнал алертов", rightCard);
    logTitle->setStyleSheet("font-size: 13px; font-weight: 600; color: #CBD5E1;");
    rightLayout->addWidget(logTitle);

    logList_ = new QListWidget(rightCard);
    logList_->setFocusPolicy(Qt::NoFocus);
    rightLayout->addWidget(logList_, 1);

    toastFrame_ = new QFrame(rightCard);
    toastFrame_->setObjectName("toastFrame");
    toastFrame_->hide();
    auto* toastLayout = new QVBoxLayout(toastFrame_);
    toastLayout->setContentsMargins(12, 10, 12, 10);
    toastLayout->setSpacing(4);

    toastTitleLabel_ = new QLabel(toastFrame_);
    toastTitleLabel_->setStyleSheet("font-size: 13px; font-weight: 700; color: #F8FAFC;");
    toastBodyLabel_ = new QLabel(toastFrame_);
    toastBodyLabel_->setStyleSheet("font-size: 12px; color: #CBD5E1;");
    toastLayout->addWidget(toastTitleLabel_);
    toastLayout->addWidget(toastBodyLabel_);
    rightLayout->addWidget(toastFrame_);

    bottomLayout->addWidget(chartCard, 1);
    bottomLayout->addWidget(rightCard);
    root->addLayout(bottomLayout, 1);

    connect(addBtn_, &QPushButton::clicked, this, &MainWindow::onAddClicked);
    connect(targetInput_, &QLineEdit::returnPressed, this, &MainWindow::onAddClicked);
    connect(deleteBtn_, &QPushButton::clicked, this, &MainWindow::onDeleteClicked);
    connect(logoutBtn_, &QPushButton::clicked, this, &MainWindow::onLogoutClicked);
    connect(table_, &QTableWidget::itemSelectionChanged, this, &MainWindow::onTableSelectionChanged);
    connect(table_, &QTableWidget::cellDoubleClicked, this, &MainWindow::onTableCellDoubleClicked);
}

void MainWindow::applyDarkTheme() {
    setStyleSheet(
        "QMainWindow, QWidget { background-color: #0B0E14; color: #E2E8F0; "
        "font-family: 'SF Pro Display', 'Inter', 'Segoe UI', sans-serif; }"
        "QFrame#cardFrame { background-color: #131722; border: 1px solid #1E2534; border-radius: 10px; }"
        "QFrame#toastFrame { background-color: #1E2433; border: 1px solid #334155; "
        "border-left: 3px solid #EF4444; border-radius: 8px; }"
        "QLineEdit { background-color: #0D111A; border: 1px solid #263042; border-radius: 6px; "
        "padding: 7px 10px; color: #F8FAFC; font-size: 13px; }"
        "QLineEdit:focus { border-color: #3B82F6; }"
        "QPushButton#primaryBtn { background-color: #3B82F6; color: #FFFFFF; border: none; "
        "border-radius: 6px; padding: 7px 16px; font-size: 13px; font-weight: 600; }"
        "QPushButton#primaryBtn:hover { background-color: #2563EB; }"
        "QPushButton#secondaryBtn { background-color: #1A202E; color: #E2E8F0; "
        "border: 1px solid #2A3346; border-radius: 6px; padding: 7px 14px; font-size: 13px; }"
        "QPushButton#secondaryBtn:hover { background-color: #232B3D; }"
        "QTableWidget { background-color: transparent; border: none; font-size: 13px; "
        "selection-background-color: #1E3A5F; selection-color: #F8FAFC; }"
        "QHeaderView::section { background-color: #131722; color: #94A3B8; border: none; "
        "border-bottom: 1px solid #1E2534; padding: 8px 12px; font-size: 12px; font-weight: 600; }"
        "QTableWidget::item { padding: 8px 12px; border-bottom: 1px solid #1A202E; }"
        "QListWidget { background-color: transparent; border: none; font-size: 12px; color: #CBD5E1; }"
        "QListWidget::item { padding: 6px 2px; border-bottom: 1px solid #1A202E; }");
}

void MainWindow::refreshAll() {
    const auto rows = backend_.rows();
    if (selectedSymbol_.empty() && !rows.empty()) {
        selectedSymbol_ = rows.front().symbol;
    }
    userLabel_->setText(QString::fromStdString(backend_.currentUsername()));
    refreshTable(rows);
    refreshChart(rows);
    refreshLogs();
}

void MainWindow::refreshTable(const std::vector<AlertRow>& rows) {
    table_->blockSignals(true);
    table_->setRowCount(static_cast<int>(rows.size()));

    int selectedRowIdx = -1;
    for (int i = 0; i < static_cast<int>(rows.size()); ++i) {
        const auto& r = rows[static_cast<size_t>(i)];
        if (r.symbol == selectedSymbol_) {
            selectedRowIdx = i;
        }

        auto* symItem = new QTableWidgetItem(QString::fromStdString(r.symbol));
        symItem->setTextAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        QFont boldFont = symItem->font();
        boldFont.setBold(true);
        symItem->setFont(boldFont);

        auto* targetItem = new QTableWidgetItem(formatRuNumber(r.targetPrice));
        targetItem->setTextAlignment(Qt::AlignCenter);

        const QString priceText = r.currentPrice ? formatRuNumber(*r.currentPrice) : QString("—");
        auto* priceItem = new QTableWidgetItem(priceText);
        priceItem->setTextAlignment(Qt::AlignCenter);

        QString deltaText = "—";
        QColor deltaColor("#94A3B8");
        if (r.currentPrice && r.targetPrice > 0.0) {
            const double deltaPct = ((*r.currentPrice - r.targetPrice) / r.targetPrice) * 100.0;
            deltaText = formatSignedPercent(deltaPct);
            deltaColor = deltaPct >= 0.0 ? QColor("#34D399") : QColor("#F87171");
        }
        auto* deltaItem = new QTableWidgetItem(deltaText);
        deltaItem->setTextAlignment(Qt::AlignCenter);
        deltaItem->setForeground(deltaColor);

        auto* activeItem = new QTableWidgetItem(r.active ? "да" : "нет");
        activeItem->setTextAlignment(Qt::AlignCenter);

        if (!r.active) {
            const QColor muted("#64748B");
            symItem->setForeground(muted);
            targetItem->setForeground(muted);
            priceItem->setForeground(muted);
            deltaItem->setForeground(muted);
            activeItem->setForeground(muted);
        }

        table_->setItem(i, 0, symItem);
        table_->setItem(i, 1, targetItem);
        table_->setItem(i, 2, priceItem);
        table_->setItem(i, 3, deltaItem);
        table_->setItem(i, 4, activeItem);
        table_->setRowHeight(i, 40);

        if (r.triggered && r.active) {
            for (int col = 0; col < 5; ++col) {
                table_->item(i, col)->setBackground(QColor(127, 29, 29, 85));
            }
        }
    }

    if (selectedRowIdx >= 0) {
        table_->selectRow(selectedRowIdx);
    }
    table_->blockSignals(false);
}

void MainWindow::refreshChart(const std::vector<AlertRow>& rows) {
    if (selectedSymbol_.empty()) {
        chartSymbolLabel_->setText("—");
        chartWidget_->setSeries("", {}, std::nullopt);
        return;
    }

    chartSymbolLabel_->setText(QString::fromStdString(selectedSymbol_));
    std::optional<double> target;
    for (const auto& r : rows) {
        if (r.symbol == selectedSymbol_) {
            target = r.targetPrice;
            break;
        }
    }
    chartWidget_->setSeries(selectedSymbol_, backend_.historyFor(selectedSymbol_), target);
}

void MainWindow::refreshLogs() {
    logList_->clear();
    for (const auto& entry : backend_.alertLogs()) {
        const QString text = QString("%1  %2\n%3")
                                 .arg(QString::fromStdString(entry.timeText))
                                 .arg(QString::fromStdString(entry.symbol))
                                 .arg(QString::fromStdString(entry.conditionText));
        auto* item = new QListWidgetItem(text, logList_);
        item->setForeground(QColor("#F87171"));
    }
}

void MainWindow::showToast(const AlertLogEntry& entry) {
    toastTitleLabel_->setText(
        QString("%1: цена достигла цели").arg(QString::fromStdString(entry.symbol)));
    toastBodyLabel_->setText(QString("Цена %1").arg(QString::fromStdString(entry.conditionText)));
    toastFrame_->show();
    toastTimer_->start(6000);
}

void MainWindow::onAddClicked() {
    QString rawPrice = targetInput_->text().trimmed();
    rawPrice.replace(',', '.');
    rawPrice.remove(' ');

    bool ok = false;
    const double target = rawPrice.toDouble(&ok);
    if (!ok) {
        statusLabel_->setStyleSheet("color: #F87171; font-size: 13px;");
        statusLabel_->setText("Некорректная цена");
        return;
    }

    const auto res = backend_.addOrUpdateTicker(tickerInput_->text().toStdString(), target);
    if (res.ok) {
        statusLabel_->setStyleSheet("color: #34D399; font-size: 13px; font-weight: 500;");
        statusLabel_->setText(QString::fromStdString(res.message));
        selectedSymbol_ = tickerInput_->text().trimmed().toUpper().toStdString();
        tickerInput_->clear();
        targetInput_->clear();
        refreshAll();
    } else {
        statusLabel_->setStyleSheet("color: #F87171; font-size: 13px;");
        statusLabel_->setText(QString::fromStdString(res.message));
    }
}

void MainWindow::onDeleteClicked() {
    if (selectedSymbol_.empty()) {
        return;
    }
    const std::string removed = selectedSymbol_;
    if (backend_.removeTicker(removed)) {
        statusLabel_->setStyleSheet("color: #94A3B8; font-size: 13px;");
        statusLabel_->setText(QString::fromStdString(removed + " удалён"));
        selectedSymbol_.clear();
        refreshAll();
    }
}

void MainWindow::onLogoutClicked() {
    backend_.logout();
    selectedSymbol_.clear();
    refreshAll();

    AuthDialog dlg(backend_, this);
    if (dlg.exec() == QDialog::Accepted) {
        refreshAll();
    }
}

void MainWindow::onTableSelectionChanged() {
    const int row = table_->currentRow();
    if (row < 0) {
        return;
    }
    auto* item = table_->item(row, 0);
    if (!item) {
        return;
    }
    selectedSymbol_ = item->text().toStdString();
    refreshChart(backend_.rows());
}

void MainWindow::onTableCellDoubleClicked(int row, int column) {
    if (row < 0 || column != 4) {
        return;
    }
    auto* item = table_->item(row, 0);
    if (!item) {
        return;
    }
    backend_.toggleTickerActive(item->text().toStdString());
    refreshAll();
}

void MainWindow::onPollTimer() {
    const auto freshAlerts = backend_.pollUpdates();
    const auto rows = backend_.rows();
    refreshTable(rows);
    refreshChart(rows);
    if (!freshAlerts.empty()) {
        refreshLogs();
        showToast(freshAlerts.front());
    }
}

}  // namespace qm::ui