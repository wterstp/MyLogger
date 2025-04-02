#include "test.h"
#include "MyLoggerAPI.h"
test::test(QWidget *parent)
    : QMainWindow(parent)
{
    ui.setupUi(this);
    MyLogger_BindBrowser(ui.textBrowser);

}

test::~test()
{}
