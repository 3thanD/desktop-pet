#include <QGuiApplication>
#include <QQmlApplicationEngine>
int main(int argc, char **argv) {
    QGuiApplication app(argc, argv);
    QQmlApplicationEngine e;
    e.loadFromModule("SmokeApp", "Main");
    return e.rootObjects().isEmpty() ? 1 : app.exec();
}
