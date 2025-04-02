// MyLoggerAPI.h
#ifndef MYLOGGER_API_H
#define MYLOGGER_API_H

#ifdef MYLOGGER_EXPORTS // 这个宏应该只在编译 MyLogger DLL 时定义
#define MYLOGGER_API __declspec(dllexport)
#else
#define MYLOGGER_API __declspec(dllimport)
#endif

#endif // MYLOGGER_API_H