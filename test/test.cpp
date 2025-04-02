#include "test.h"
#include "MyLogger.h"
test::test(QWidget *parent)
    : QMainWindow(parent)
{
    ui.setupUi(this);
   // MyLogger::getInstance().bindQtWidget(ui.textBrowser);

}

test::~test()
{}
