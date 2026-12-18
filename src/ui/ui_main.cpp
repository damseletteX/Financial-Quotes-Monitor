#include "app_backend.hpp"
#include "main_window.hpp"

#include <QApplication>
#include <exception>
#include <iostream>

int main(int argc, char** argv) {
    QApplication app(argc, argv);
    try {
        const std::string dbPath = argc > 1 ? argv[1] : "quotes.db";
        qm::ui::AppBackend backend(dbPath);
        qm::ui::MainWindow window(backend);
        window.show();
        return app.exec();
    } catch (const std::exception& ex) {
        std::cerr << "UI fatal error: " << ex.what() << "\n";
        return 1;
    }
}