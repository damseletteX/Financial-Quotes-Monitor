#pragma once

#include "ui_services.hpp"

#include <QLineEdit>
#include <QMainWindow>
#include <QPushButton>
#include <QSystemTrayIcon>
#include <QTableWidget>
#include <QTimer>

class MainWindow final : public QMainWindow {
    Q_OBJECT

public:
    MainWindow(app::ui::IAuthService& auth_service,
               app::ui::IPortfolioService& portfolio_service,
               QWidget* parent = nullptr);

private slots:
    void onLoginClicked();
    void onRegisterClicked();
    void onVerifyClicked();
    void onAddAssetClicked();
    void onRemoveAssetClicked();
    void refreshPortfolioTable();

private:
    void handleAlertOnUiThread(const app::ui::Alert& alert);
    static QString authResultToMessage(app::ui::AuthResult result);

    app::ui::IAuthService& auth_;
    app::ui::IPortfolioService& portfolio_;

    QLineEdit* user_edit_{nullptr};
    QLineEdit* email_edit_{nullptr};
    QLineEdit* pass_edit_{nullptr};
    QLineEdit* code_edit_{nullptr};

    QLineEdit* symbol_edit_{nullptr};
    QLineEdit* threshold_edit_{nullptr};
    QTableWidget* table_{nullptr};

    QSystemTrayIcon* tray_{nullptr};
    QTimer* refresh_timer_{nullptr};
};