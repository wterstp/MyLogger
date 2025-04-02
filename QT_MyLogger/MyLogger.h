// MyLogger.h
#ifndef MYLOGGER_H
#define MYLOGGER_H

#ifdef MYLOGGER_EXPORTS // 由 DLL 项目定义
#define MYLOGGER_API __declspec(dllexport)
#else
#define MYLOGGER_API __declspec(dllimport)
#endif

#include <string>
#include <memory> // For std::unique_ptr
#include <cstdarg> // For va_list, va_start, va_end

// !!! --- 重要改动：包含 fmt 头文件 --- !!!
// 用户代码在编译时需要这个头文件来进行宏内部的格式化
// 确保 spdlog 的 include 路径在项目中设置正确
#include <spdlog/fmt/fmt.h>
// 如果 spdlog 版本较旧或结构不同，可能需要包含 bundled 版本
// #include <spdlog/fmt/bundled/core.h> // 包含 vformat 等
// #include <spdlog/fmt/bundled/format.h>

// 前向声明 Qt 类 (如果需要 Qt 支持)
#ifdef QT_CORE_LIB
class QTextBrowser;
class QTextEdit;
class QMutex;
#include <QString>
#include <QtGlobal>
#endif

// 定义日志级别枚举，替代 spdlog::level::level_enum
enum class LogLevel {
	Trace, Debug, Info, Warn, Error, Critical, Off
};

// 前向声明实现类
class MyLoggerImpl;

class MYLOGGER_API MyLogger
{
private:
	std::unique_ptr<MyLoggerImpl> pimpl; // 指向实现的指针 (Pimpl)
	bool loggingEnabled; // 日志开关
	MyLogger();
	MyLogger(const MyLogger&) = delete;
	MyLogger& operator=(const MyLogger&) = delete;

public:
	static MyLogger& getInstance();
	~MyLogger();
	void setLoggingEnabled(bool enabled);
	bool isLoggingEnabled() const;
#ifdef QT_CORE_LIB
	void bindQtWidget(QTextBrowser* textBrowser);
	void bindQtWidget(QTextEdit* textEdit);
#endif
	// --- 公共日志接口接收格式化好的字符串 ---
	void log(LogLevel level, const char* file, int line, const char* function, const std::string& message);
	void info(const char* file, int line, const char* function, const std::string& message);
	void warn(const char* file, int line, const char* function, const std::string& message);
	void error(const char* file, int line, const char* function, const std::string& message);
	void critical(const char* file, int line, const char* function, const std::string& message);
#ifdef QT_CORE_LIB
	void qt_log(LogLevel level, const char* file, int line, const char* function, const std::string& message);
	void qt_info(const char* file, int line, const char* function, const std::string& message);
	void qt_warn(const char* file, int line, const char* function, const std::string& message);
	void qt_error(const char* file, int line, const char* function, const std::string& message);
	void qt_critical(const char* file, int line, const char* function, const std::string& message);
	void both_log(LogLevel level, const char* file, int line, const char* function, const std::string& message);
	void both_info(const char* file, int line, const char* function, const std::string& message);
	void both_warn(const char* file, int line, const char* function, const std::string& message);
	void both_error(const char* file, int line, const char* function, const std::string& message);
	void both_critical(const char* file, int line, const char* function, const std::string& message);
#endif
private:
	// Pimpl 实现细节隐藏
};


// --- 内部格式化辅助函数 (现在在头文件中完成格式化) ---
namespace MyLoggerInternal {
	// !!! --- 重要改动：格式化逻辑移到这里 --- !!!
	// 这个 inline 函数现在直接使用 fmtlib 进行格式化
	// 它不再调用 DLL 导出的函数
	inline std::string format_message_variadic(const char* fmt_str, ...) {
		va_list args;
		va_start(args, fmt_str);
		std::string formatted_message;
		try {
			// 直接在这里调用 fmt::vformat
			fmt::string_view fmt_view{ fmt_str };
			formatted_message = fmt::vformat(fmt_view, fmt::make_format_args(args));
		}
		catch (const std::exception& e) {
			// 异常处理：返回错误信息而不是崩溃
			try {
				formatted_message = fmt::format("[MyLogger Formatting Error: {} in format string \"{}\"]", e.what(), fmt_str);
			}
			catch (...) {
				formatted_message = "[MyLogger Formatting Error: Exception occurred & failed to format error message]";
			}
		}
		catch (...) {
			try {
				formatted_message = fmt::format("[MyLogger Unknown Formatting Error in format string \"{}\"]", fmt_str);
			}
			catch (...) {
				formatted_message = "[MyLogger Unknown Formatting Error & failed to format error message]";
			}
		}
		va_end(args);
		return formatted_message;
	}
	// !!! --- 移除 format_message_va 的声明 --- !!!
	// MYLOGGER_API std::string format_message_va(const char* fmt, va_list args); // 不再需要导出
} // namespace MyLoggerInternal


// 使用 __func__ (C++11) 或 __FUNCTION__ (编译器扩展)
#ifndef __func__
#define __func__ __FUNCTION__
#endif

// --- 日志宏保持不变，它们调用 format_message_variadic ---
#define LOG_INFO(fmt, ...) \
    do { \
        if (MyLogger::getInstance().isLoggingEnabled()) { \
            MyLogger::getInstance().info(__FILE__, __LINE__, __func__, MyLoggerInternal::format_message_variadic(fmt, ##__VA_ARGS__)); \
        } \
    } while(0)

#define LOG_WARN(fmt, ...) \
    do { \
        if (MyLogger::getInstance().isLoggingEnabled()) { \
            MyLogger::getInstance().warn(__FILE__, __LINE__, __func__, MyLoggerInternal::format_message_variadic(fmt, ##__VA_ARGS__)); \
        } \
    } while(0)

#define LOG_ERROR(fmt, ...) \
    do { \
        if (MyLogger::getInstance().isLoggingEnabled()) { \
            MyLogger::getInstance().error(__FILE__, __LINE__, __func__, MyLoggerInternal::format_message_variadic(fmt, ##__VA_ARGS__)); \
        } \
    } while(0)

#define LOG_CRITICAL(fmt, ...) \
    do { \
        if (MyLogger::getInstance().isLoggingEnabled()) { \
            MyLogger::getInstance().critical(__FILE__, __LINE__, __func__, MyLoggerInternal::format_message_variadic(fmt, ##__VA_ARGS__)); \
        } \
    } while(0)


#ifdef QT_CORE_LIB
#define QT_INFO(fmt, ...) \
    do { \
        if (MyLogger::getInstance().isLoggingEnabled()) { \
            MyLogger::getInstance().qt_info(__FILE__, __LINE__, __func__, MyLoggerInternal::format_message_variadic(fmt, ##__VA_ARGS__)); \
        } \
    } while(0)

#define QT_WARN(fmt, ...) \
    do { \
        if (MyLogger::getInstance().isLoggingEnabled()) { \
            MyLogger::getInstance().qt_warn(__FILE__, __LINE__, __func__, MyLoggerInternal::format_message_variadic(fmt, ##__VA_ARGS__)); \
        } \
    } while(0)

#define QT_ERROR(fmt, ...) \
    do { \
        if (MyLogger::getInstance().isLoggingEnabled()) { \
            MyLogger::getInstance().qt_error(__FILE__, __LINE__, __func__, MyLoggerInternal::format_message_variadic(fmt, ##__VA_ARGS__)); \
        } \
    } while(0)

#define QT_CRITICAL(fmt, ...) \
    do { \
        if (MyLogger::getInstance().isLoggingEnabled()) { \
            MyLogger::getInstance().qt_critical(__FILE__, __LINE__, __func__, MyLoggerInternal::format_message_variadic(fmt, ##__VA_ARGS__)); \
        } \
    } while(0)


#define LOG_BOTH_INFO(fmt, ...) \
    do { \
        if (MyLogger::getInstance().isLoggingEnabled()) { \
            MyLogger::getInstance().both_info(__FILE__, __LINE__, __func__, MyLoggerInternal::format_message_variadic(fmt, ##__VA_ARGS__)); \
        } \
    } while(0)

#define LOG_BOTH_WARN(fmt, ...) \
    do { \
        if (MyLogger::getInstance().isLoggingEnabled()) { \
            MyLogger::getInstance().both_warn(__FILE__, __LINE__, __func__, MyLoggerInternal::format_message_variadic(fmt, ##__VA_ARGS__)); \
        } \
    } while(0)

#define LOG_BOTH_ERROR(fmt, ...) \
    do { \
        if (MyLogger::getInstance().isLoggingEnabled()) { \
            MyLogger::getInstance().both_error(__FILE__, __LINE__, __func__, MyLoggerInternal::format_message_variadic(fmt, ##__VA_ARGS__)); \
        } \
    } while(0)

#define LOG_BOTH_CRITICAL(fmt, ...) \
    do { \
        if (MyLogger::getInstance().isLoggingEnabled()) { \
            MyLogger::getInstance().both_critical(__FILE__, __LINE__, __func__, MyLoggerInternal::format_message_variadic(fmt, ##__VA_ARGS__)); \
        } \
    } while(0)

#endif // QT_CORE_LIB

#endif // MYLOGGER_H