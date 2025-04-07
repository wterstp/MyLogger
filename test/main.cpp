#include "test.h"
#include <QtWidgets/QApplication>
#include "MyLoggerAPI.h"
#include <QApplication>

int main(int argc, char* argv[])
{
	QApplication a(argc, argv);
	MyLogger_SetEnabled(true);
	test w;
	w.show();

	int b = 1;
	QString aa = "hello";

	LOG_BOTH_ERROR("{}:{}", aa.toStdString(),b);
	

	return a.exec();
}
