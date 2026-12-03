#include "main_window.hpp"

#include <QDoubleValidator>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QMessageBox>
#include <QMetaObject>
#include <QRegularExpressionValidator>
#include <QStyle>
#include <QVBoxLayout>
#include <QWidget>

MainWindow::MainWindow(app::ui::IAuthService& auth_service,
                       app::ui::IPortfolioService& portfolio_service,
                       QWidget* parent)
    : QMainWindow(parent)
    , auth_(auth_service)
    , portfolio_(portfolio_service) {
    auto* central = new QWidget(this);
    auto* root_layout = new QVBoxLayout(central);

    auto* auth_layout = new QHBoxLayout();
    user_edit_ = new QLineEdit(this);
    user_edit_->setPlaceholderText("username");
    email_edit_ = new QLineEdit(this);
    email_edit_->setPlaceholderText("email");
    pass_edit_ = new QLineEdit(this);
    pass_edit_->setPlaceholderText("password");
    pass_edit_->setEchoMode(QLineEdit::Password);
    code_edit_ = new QLineEdit(this);
    code_edit_->setPlaceholderText("2FA code");

    auto* login_btn = new QPushButton("Login", this);
    auto* reg_btn = new QPushButton("Register", this);
    auto* verify_btn = new QPushButton("Verify", this);

    auth_layout->addWidget(user_edit_);
    auth_layout->addWidget(email_edit_);
    auth_layout->addWidget(pass_edit_);
    auth_layout->addWidget(login_btn);
    auth_layout->addWidget(reg_btn);
    auth_layout->addWidget(code_edit_);
    auth_layout->addWidget(verify_btn);
    root_layout->addLayout(auth_layout);

    auto* asset_layout = new QHBoxLayout();
    symbol_edit_ = new QLineEdit(this);
    symbol_edit_->setPlaceholderText("BTCUSDT");
    symbol_edit_->setValidator(
        new QRegularExpressionValidator(QRegularExpression("[A-Za-z0-9]{2,20}"), this));

    threshold_edit_ = new QLineEdit(this);
    threshold_edit_->setPlaceholderText("Target price");
    threshold_edit_->setValidator(new QDoubleValidator(0.0, 1e12, 6, this));

    auto* add_btn = new QPushButton("Add Asset", this);
    auto* remove_btn = new QPushButton("Remove Selected", this);

    asset_layout->addWidget(symbol_edit_);
    asset_layout->addWidget(threshold_edit_);
    asset_layout->addWidget(add_btn);
    asset_layout->addWidget(remove_btn);
    root_layout->addLayout(asset_layout);

    table_ = new QTableWidget(0, 5, this);
    table_->setHorizontalHeaderLabels({"ID", "Symbol", "Last Price", "Target", "Enabled"});
    table_->horizontalHeader()->setStretchLastSection(true);
    table_->setSelectionBehavior(QAbstractItemView::SelectRows);
    table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    root_layout->addWidget(table_);

    setCentralWidget(central);
    resize(820, 480);

    tray_ = new QSystemTrayIcon(style()->standardIcon(QStyle::SP_ComputerIcon), this);
    tray_->show();

    connect(login_btn, &QPushButton::clicked, this, &MainWindow::onLoginClicked);
    connect(reg_btn, &QPushButton::clicked, this, &MainWindow::onRegisterClicked);
    connect(verify_btn, &QPushButton::clicked, this, &MainWindow::onVerifyClicked);
    connect(add_btn, &QPushButton::clicked, this, &MainWindow::onAddAssetClicked);
    connect(remove_btn, &QPushButton::clicked, this, &MainWindow::onRemoveAssetClicked);

    portfolio_.onAlert([this](const app::ui::Alert& alert) {
        QMetaObject::invokeMethod(
            this,
            [this, alert]() { handleAlertOnUiThread(alert); },
            Qt::QueuedConnection);
    });

    refresh_timer_ = new QTimer(this);
    connect(refresh_timer_, &QTimer::timeout, this, &MainWindow::refreshPortfolioTable);
    refresh_timer_->start(1000);
}

QString MainWindow::authResultToMessage(app::ui::AuthResult result) {
    switch (result) {
    case app::ui::AuthResult::Ok:
        return "Success.";
    case app::ui::AuthResult::NeedCode:
        return "Verification code required. Enter the code and click Verify.";
    case app::ui::AuthResult::BadCredentials:
        return "Invalid credentials or verification code.";
    case app::ui::AuthResult::UserExists:
        return "A user with this username already exists.";
    case app::ui::AuthResult::InvalidInput:
        return "Please check your input fields.";
    case app::ui::AuthResult::Error:
    default:
        return "Authentication service error.";
    }
}

void MainWindow::onLoginClicked() {
    auto res = auth_.login(
        user_edit_->text().trimmed().toStdString(),
        pass_edit_->text().toStdString());
    QMessageBox::information(this, "Auth", authResultToMessage(res));
    refreshPortfolioTable();
}

void MainWindow::onRegisterClicked() {
    auto res = auth_.registerUser(
        user_edit_->text().trimmed().toStdString(),
        email_edit_->text().trimmed().toStdString(),
        pass_edit_->text().toStdString());
    QMessageBox::information(this, "Registration", authResultToMessage(res));
}

void MainWindow::onVerifyClicked() {
    auto res = auth_.verifyCode(
        user_edit_->text().trimmed().toStdString(),
        code_edit_->text().trimmed().toStdString());
    QMessageBox::information(this, "2FA", authResultToMessage(res));
    refreshPortfolioTable();
}

void MainWindow::onAddAssetClicked() {
    QString sym = symbol_edit_->text().trimmed().toUpper();
    bool ok = false;
    double target = threshold_edit_->text().replace(',', '.').toDouble(&ok);
    if (sym.isEmpty() || !ok || target <= 0.0) {
        QMessageBox::warning(this, "Input", "Enter valid symbol (e.g. BTCUSDT) and positive target.");
        return;
    }

    if (!portfolio_.addAsset(sym.toStdString(), target)) {
        QMessageBox::warning(this, "Portfolio", "Failed to add asset. Check if you are logged in.");
        return;
    }
    symbol_edit_->clear();
    threshold_edit_->clear();
    refreshPortfolioTable();
}

void MainWindow::onRemoveAssetClicked() {
    int row = table_->currentRow();
    if (row < 0 || !table_->item(row, 0)) {
        return;
    }
    bool ok = false;
    qint64 id = table_->item(row, 0)->text().toLongLong(&ok);
    if (ok && portfolio_.removeAsset(static_cast<std::int64_t>(id))) {
        refreshPortfolioTable();
    }
}

void MainWindow::refreshPortfolioTable() {
    std::vector<app::ui::AssetSnapshot> rows = portfolio_.snapshot();
    table_->setRowCount(static_cast<int>(rows.size()));

    for (int i = 0; i < static_cast<int>(rows.size()); ++i) {
        const auto& s = rows[static_cast<std::size_t>(i)];
        table_->setItem(i, 0, new QTableWidgetItem(QString::number(s.config.id)));
        table_->setItem(i, 1, new QTableWidgetItem(QString::fromStdString(s.config.symbol)));
        table_->setItem(i, 2, new QTableWidgetItem(QString::number(s.last_price, 'f', 4)));
        table_->setItem(i, 3, new QTableWidgetItem(QString::number(s.config.target_price, 'f', 4)));
        table_->setItem(i, 4, new QTableWidgetItem(s.config.enabled ? "Yes" : "No"));
    }
}

void MainWindow::handleAlertOnUiThread(const app::ui::Alert& alert) {
    refreshPortfolioTable();
    QString msg = QString("%1 reached %2 (threshold: %3)")
                      .arg(QString::fromStdString(alert.symbol))
                      .arg(alert.price, 0, 'f', 4)
                      .arg(alert.threshold, 0, 'f', 4);
    tray_->showMessage("Price Alert", msg, QSystemTrayIcon::Information, 5000);
}