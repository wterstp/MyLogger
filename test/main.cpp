#include "test.h"
#include <QtWidgets/QApplication>
#include "MyLogger.h"
#include <QApplication>

int main(int argc, char* argv[])
{
	QApplication a(argc, argv);
	MyLogger::getInstance().setLoggingEnabled(true);
	test w;
	w.show();

	int b = 1;
	QString aa = "hello";
	LOG_INFO_FMT("{}", b);
	QT_INFO_FMT("{}", b);

	return a.exec();
}
