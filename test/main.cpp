#include "test.h"
#include <QtWidgets/QApplication>
#include "MyLogger.h"
#include <QApplication>

int main(int argc, char* argv[])
{
	QApplication a(argc, argv);
	MyLogger::getInstance().setLoggingEnabled(false);
	test w;
	w.show();

	int b = 1;
	QString aa = "hello";
	LOG_INFO() << b;
	QT_INFO() << b << aa.toStdString();
	LOG_BOTH_INFO() << b << aa.toStdString();
	return a.exec();
}
