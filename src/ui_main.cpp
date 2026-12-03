#include <QApplication>
#include <chrono>

#include "app_backend.hpp"
#include "db/Database.h"
#include "main_window.hpp"
#include "network_worker.h"
#include "quote.h"
#include "thread_safe_queue.h"

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);

    qm::Database db("quotes.db");
    ThreadSafeQueue<Quote> quoteQueue;
    NetworkWorker networkWorker(quoteQueue, std::chrono::seconds(5));

    ui::AppBackend backend(db, quoteQueue, networkWorker);
    backend.startConsumer();
    networkWorker.start();

    ui::MainWindow window(backend, backend);
    window.show();

    const int rc = app.exec();

    networkWorker.stop();
    quoteQueue.shutdown();
    backend.stopConsumer();

    return rc;
}