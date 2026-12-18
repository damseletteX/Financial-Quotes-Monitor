#pragma once

#include <QFrame>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMainWindow>
#include <QPushButton>
#include <QTableWidget>
#include <QTimer>
#include <QWidget>
#include <optional>
#include <string>
#include <vector>

#include "app_backend.hpp"

namespace qm::ui {

class PriceChartWidget final : public QWidget {
    Q_OBJECT

public:
    explicit PriceChartWidget(QWidget* parent = nullptr);

    void setSeries(const std::string& symbol,
                   const std::vector<PricePoint>& points,
                   std::optional<double> targetPrice);

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    std::string symbol_;
    std::vector<PricePoint> points_;
    std::optional<double> targetPrice_;
};

class MainWindow final : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(IQuoteBackend& backend, QWidget* parent = nullptr);
    ~MainWindow() override = default;

private slots:
    void onAddClicked();
    void onDeleteClicked();
    void onLogoutClicked();
    void onTableSelectionChanged();
    void onTableCellDoubleClicked(int row, int column);
    void onPollTimer();

private:
    void setupUi();
    void applyDarkTheme();
    void refreshAll();
    void refreshTable(const std::vector<AlertRow>& rows);
    void refreshChart(const std::vector<AlertRow>& rows);
    void refreshLogs();
    void showToast(const AlertLogEntry& entry);

    IQuoteBackend& backend_;
    std::string selectedSymbol_;

    QLabel* userLabel_ = nullptr;
    QPushButton* logoutBtn_ = nullptr;

    QLineEdit* tickerInput_ = nullptr;
    QLineEdit* targetInput_ = nullptr;
    QPushButton* addBtn_ = nullptr;
    QLabel* statusLabel_ = nullptr;
    QPushButton* deleteBtn_ = nullptr;

    QTableWidget* table_ = nullptr;
    QLabel* chartSymbolLabel_ = nullptr;
    PriceChartWidget* chartWidget_ = nullptr;

    QListWidget* logList_ = nullptr;
    QFrame* toastFrame_ = nullptr;
    QLabel* toastTitleLabel_ = nullptr;
    QLabel* toastBodyLabel_ = nullptr;

    QTimer* pollTimer_ = nullptr;
    QTimer* toastTimer_ = nullptr;
};

}  // namespace qm::ui