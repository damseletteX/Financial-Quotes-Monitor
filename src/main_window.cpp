#include <QApplication>
#include "main_window.hpp"

#include <QAbstractItemView>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QMessageBox>
#include <QMetaObject>
#include <QRegularExpression>
#include <QRegularExpressionValidator>
#include <QStringList>
#include <QVBoxLayout>
#include <QWidget>

namespace ui {

MainWindow::MainWindow(IAuthService& authService,
                       IPortfolioService& portfolioService,
                       QWidget* parent)
    : QMainWindow(parent),
      auth_(authService),
      portfolio_(portfolioService) {
    setupUi();

    tray_ = new QSystemTrayIcon(this);
    tray_->setIcon(QApplication::windowIcon());
    tray_->show();

    portfolio_.onAlert([this](const PriceAlert& alert) {
        QMetaObject::invokeMethod(
            this,
            [this, alert]() { showAlertNotification(alert); },
            Qt::QueuedConnection);
    });

    refreshTimer_ = new QTimer(this);
    refreshTimer_->setInterval(1000);
    connect(refreshTimer_, &QTimer::timeout, this, &MainWindow::refreshTable);
    refreshTimer_->start();

    refreshTable();
}

void MainWindow::setupUi() {
    setWindowTitle("Financial Quotes Monitor");
    resize(900, 500);

    auto* central = new QWidget(this);
    auto* rootLayout = new QVBoxLayout(central);

    // 1. Auth bar (matches UserRepository: username + password)
    auto* authLayout = new QHBoxLayout();
    usernameEdit_ = new QLineEdit(central);
    usernameEdit_->setPlaceholderText("username");

    passwordEdit_ = new QLineEdit(central);
    passwordEdit_->setPlaceholderText("password");
    passwordEdit_->setEchoMode(QLineEdit::Password);

    loginBtn_ = new QPushButton("Login", central);
    registerBtn_ = new QPushButton("Register", central);

    authLayout->addWidget(usernameEdit_);
    authLayout->addWidget(passwordEdit_);
    authLayout->addWidget(loginBtn_);
    authLayout->addWidget(registerBtn_);
    rootLayout->addLayout(authLayout);

    // 2. Asset boundaries bar (matches QuoteRepository: quote_name, lower_boundary < upper_boundary)
    auto* assetLayout = new QHBoxLayout();
    symbolEdit_ = new QLineEdit(central);
    symbolEdit_->setPlaceholderText("BTCUSDT");
    symbolEdit_->setText("BTCUSDT");
    symbolEdit_->setValidator(new QRegularExpressionValidator(
        QRegularExpression("[A-Za-z0-9]{2,20}"), symbolEdit_));
    connect(symbolEdit_, &QLineEdit::textEdited, this, [this](const QString& text) {
        const QString upper = text.toUpper();
        if (upper != text) {
            const int pos = symbolEdit_->cursorPosition();
            symbolEdit_->setText(upper);
            symbolEdit_->setCursorPosition(pos);
        }
    });

    lowerEdit_ = new QLineEdit(central);
    lowerEdit_->setPlaceholderText("Lower boundary");

    upperEdit_ = new QLineEdit(central);
    upperEdit_->setPlaceholderText("Upper boundary");

    saveAssetBtn_ = new QPushButton("Save Asset", central);
    removeAssetBtn_ = new QPushButton("Remove Selected", central);

    assetLayout->addWidget(symbolEdit_);
    assetLayout->addWidget(lowerEdit_);
    assetLayout->addWidget(upperEdit_);
    assetLayout->addWidget(saveAssetBtn_);
    assetLayout->addWidget(removeAssetBtn_);
    rootLayout->addLayout(assetLayout);

    // 3. Portfolio table
    table_ = new QTableWidget(0, 5, central);
    table_->setHorizontalHeaderLabels(
        QStringList{"Symbol", "Last Price", "Lower", "Upper", "Status"});
    table_->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    table_->setSelectionBehavior(QAbstractItemView::SelectRows);
    table_->setSelectionMode(QAbstractItemView::SingleSelection);
    table_->setEditTriggers(QAbstractItemView::NoEditTriggers);

    rootLayout->addWidget(table_);
    setCentralWidget(central);

    connect(loginBtn_, &QPushButton::clicked, this, &MainWindow::handleLogin);
    connect(registerBtn_, &QPushButton::clicked, this, &MainWindow::handleRegister);
    connect(saveAssetBtn_, &QPushButton::clicked, this, &MainWindow::handleUpsertAsset);
    connect(removeAssetBtn_, &QPushButton::clicked, this, &MainWindow::handleRemoveSelected);
}

void MainWindow::handleLogin() {
    const auto res = auth_.login(
        usernameEdit_->text().trimmed().toStdString(),
        passwordEdit_->text().toStdString());
    QMessageBox::information(this, "Auth", QString::fromStdString(res.message));
    refreshTable();
}

void MainWindow::handleRegister() {
    const auto res = auth_.registerUser(
        usernameEdit_->text().trimmed().toStdString(),
        passwordEdit_->text().toStdString());
    QMessageBox::information(this, "Auth", QString::fromStdString(res.message));
    refreshTable();
}

void MainWindow::handleUpsertAsset() {
    bool okLower = false;
    bool okUpper = false;
    const double lower = lowerEdit_->text().trimmed().toDouble(&okLower);
    const double upper = upperEdit_->text().trimmed().toDouble(&okUpper);

    if (!okLower || !okUpper || lower <= 0.0 || upper <= 0.0 || lower >= upper) {
        QMessageBox::warning(
            this,
            "Input",
            "Enter valid positive numbers with Lower < Upper.");
        return;
    }

    const auto res = portfolio_.upsertAsset(
        symbolEdit_->text().trimmed().toStdString(),
        lower,
        upper);
    QMessageBox::information(this, "Portfolio", QString::fromStdString(res.message));
    refreshTable();
}

void MainWindow::handleRemoveSelected() {
    const int row = table_->currentRow();
    if (row < 0) {
        QMessageBox::warning(this, "Portfolio", "Select a row first.");
        return;
    }

    auto* symItem = table_->item(row, 0);
    if (!symItem) {
        return;
    }

    const auto res = portfolio_.removeAsset(symItem->text().toStdString());
    QMessageBox::information(this, "Portfolio", QString::fromStdString(res.message));
    refreshTable();
}

void MainWindow::refreshTable() {
    const auto rows = portfolio_.snapshot();
    table_->setRowCount(static_cast<int>(rows.size()));

    for (int i = 0; i < static_cast<int>(rows.size()); ++i) {
        const auto& r = rows[static_cast<std::size_t>(i)];

        QString priceText = "-";
        if (r.lastPrice.has_value()) {
            priceText = QString::number(static_cast<double>(*r.lastPrice), 'f', 4);
        }

        QString statusText = "Waiting";
        if (r.lastPrice.has_value()) {
            switch (r.status) {
                case QuoteStatus::OK:
                    statusText = "OK";
                    break;
                case QuoteStatus::NOT_FOUND:
                    statusText = "Not Found";
                    break;
                case QuoteStatus::RATE_LIMIT:
                    statusText = "Rate Limit";
                    break;
                case QuoteStatus::NETWORK_ERROR:
                    statusText = "Network Error";
                    break;
            }
        }

        table_->setItem(i, 0, new QTableWidgetItem(QString::fromStdString(r.symbol)));
        table_->setItem(i, 1, new QTableWidgetItem(priceText));
        table_->setItem(i, 2, new QTableWidgetItem(QString::number(r.lowerBoundary, 'f', 4)));
        table_->setItem(i, 3, new QTableWidgetItem(QString::number(r.upperBoundary, 'f', 4)));
        table_->setItem(i, 4, new QTableWidgetItem(statusText));
    }
}

void MainWindow::showAlertNotification(const PriceAlert& alert) {
    const QString direction = alert.isLowerBreach ? "fell below lower" : "rose above upper";
    const QString msg = QString("%1 price %2 %3 boundary %4")
                            .arg(QString::fromStdString(alert.symbol))
                            .arg(direction)
                            .arg(QString::number(static_cast<double>(alert.price), 'f', 4))
                            .arg(QString::number(alert.boundary, 'f', 4));

    if (tray_ && tray_->isSystemTrayAvailable()) {
        tray_->showMessage("Price Alert", msg, QSystemTrayIcon::Warning, 5000);
    } else {
        QMessageBox::warning(this, "Price Alert", msg);
    }
}

}  // namespace ui