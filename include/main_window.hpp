#pragma once

#include <QLineEdit>
#include <QMainWindow>
#include <QPushButton>
#include <QSystemTrayIcon>
#include <QTableWidget>
#include <QTimer>

#include "ui_services.hpp"

namespace ui {

    class MainWindow final : public QMainWindow {
        Q_OBJECT

    public:
        MainWindow(IAuthService& authService,
                   IPortfolioService& portfolioService,
                   QWidget* parent = nullptr);
        ~MainWindow() override = default;

    private slots:
        void handleLogin();
        void handleRegister();
        void handleUpsertAsset();
        void handleRemoveSelected();
        void refreshTable();

    private:
        void setupUi();
        void showAlertNotification(const PriceAlert& alert);

        IAuthService& auth_;
        IPortfolioService& portfolio_;

        QLineEdit* usernameEdit_ = nullptr;
        QLineEdit* passwordEdit_ = nullptr;
        QPushButton* loginBtn_ = nullptr;
        QPushButton* registerBtn_ = nullptr;

        QLineEdit* symbolEdit_ = nullptr;
        QLineEdit* lowerEdit_ = nullptr;
        QLineEdit* upperEdit_ = nullptr;
        QPushButton* saveAssetBtn_ = nullptr;
        QPushButton* removeAssetBtn_ = nullptr;

        QTableWidget* table_ = nullptr;
        QTimer* refreshTimer_ = nullptr;
        QSystemTrayIcon* tray_ = nullptr;
    };

}  // namespace ui