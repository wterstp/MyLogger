#include "test.h"
#include "MyLoggerAPI.h"
test::test(QWidget *parent)
    : QMainWindow(parent)
{
    ui.setupUi(this);
    //MyLogger_BindBrowser(ui.textBrowser);
    MyLogger_BindEdit(ui.textEdit);
}

test::~test()
{}
