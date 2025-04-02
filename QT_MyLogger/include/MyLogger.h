// MyLogger.h
#ifndef MYLOGGER_H
#define MYLOGGER_H

#ifdef MYLOGGER_EXPORTS // 由 DLL 项目定义
#define MYLOGGER_API __declspec(dllexport)
#else
#define MYLOGGER_API __declspec(dllimport)
#endif

#include <string>
#include <memory>    // For std::unique_ptr
#include <sstream>   // For std::ostringstream (for LogStream)
#include <iostream>  // For std::cerr in LogStream error handling
#include <exception> // For std::exception
// #include <cstdarg> // 不再需要 va_list

// --- Include for fmt-style macros ---
// Users wanting to use the _FMT macros need this header available at compile time.
// spdlog includes fmt, ensure spdlog headers are available or include fmt directly.
// It's generally better if the user's project includes spdlog properly.
// We include the necessary fmt part directly here for the macros.
#include <spdlog/fmt/fmt.h> // For fmt::format and FMT_STRING
// If using bundled fmt with older spdlog:
// #include <spdlog/fmt/bundled/core.h>
// #include <spdlog/fmt/bundled/format.h>

// 前向声明 Qt 类 (如果需要 Qt 支持)
#ifdef QT_CORE_LIB
class QTextBrowser;
class QTextEdit;
class QMutex;
#include <QString>
#include <QtGlobal>
#endif

// 定义日志级别枚举
enum class LogLevel {
	Trace, Debug, Info, Warn, Error, Critical, Off
};

// 定义日志目标枚举 (用于流式)
namespace MyLoggerInternal {
	enum class LogTarget {
		FileConsole,
#ifdef QT_CORE_LIB
		QtOnly,
		Both
#endif
	};
} // namespace MyLoggerInternal


// 前向声明实现类
class MyLoggerImpl;

class MYLOGGER_API MyLogger
{
private:
	std::unique_ptr<MyLoggerImpl> pimpl;
	bool loggingEnabled;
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

	// --- 公共日志接口，接收最终的字符串 ---
	// 被 LogStream 和 *_FMT 宏调用
	void log(LogLevel level, const char* file, int line, const char* function, const std::string& message);
#ifdef QT_CORE_LIB
	void qt_log(LogLevel level, const char* file, int line, const char* function, const std::string& message);
	void both_log(LogLevel level, const char* file, int line, const char* function, const std::string& message);
#endif

	// --- 特定级别的公共接口 (非模板，保持 DLL 接口简单) ---
	// 这些被 *_FMT 宏直接调用
	void info(const char* file, int line, const char* function, const std::string& message);
	void warn(const char* file, int line, const char* function, const std::string& message);
	void error(const char* file, int line, const char* function, const std::string& message);
	void critical(const char* file, int line, const char* function, const std::string& message);
#ifdef QT_CORE_LIB
	void qt_info(const char* file, int line, const char* function, const std::string& message);
	void qt_warn(const char* file, int line, const char* function, const std::string& message);
	void qt_error(const char* file, int line, const char* function, const std::string& message);
	void qt_critical(const char* file, int line, const char* function, const std::string& message);
	void both_info(const char* file, int line, const char* function, const std::string& message);
	void both_warn(const char* file, int line, const char* function, const std::string& message);
	void both_error(const char* file, int line, const char* function, const std::string& message);
	void both_critical(const char* file, int line, const char* function, const std::string& message);
#endif

private:
	// Pimpl 实现细节隐藏
};


namespace MyLoggerInternal {

	// --- 流式日志实现 (保持不变) ---
	class LogStream {
	private:
		std::ostringstream buffer_{};
		LogLevel level_;
		LogTarget target_;
		const char* file_;
		int line_;
		const char* func_;
		bool is_enabled_;
	public:
		LogStream(LogLevel level, LogTarget target, const char* file, int line, const char* func)
			: level_(level), target_(target), file_(file), line_(line), func_(func),
			is_enabled_(MyLogger::getInstance().isLoggingEnabled())
		{
		}

		~LogStream() {
			if (is_enabled_) {
				std::string message = buffer_.str();
				if (!message.empty()) {
					try {
						switch (target_) {
						case LogTarget::FileConsole:
							MyLogger::getInstance().log(level_, file_, line_, func_, message);
							break;
#ifdef QT_CORE_LIB
						case LogTarget::QtOnly:
							MyLogger::getInstance().qt_log(level_, file_, line_, func_, message);
							break;
						case LogTarget::Both:
							MyLogger::getInstance().both_log(level_, file_, line_, func_, message);
							break;
#endif
						default: // Add a default case or handle potential unhandled cases
                            std::cerr << "MyLogger Error: Unknown LogTarget in LogStream destructor." << std::endl;
                            break;
						}
					}
					catch (const std::exception& e) {
						// Use cerr for logging errors as the logger itself might be failing
						std::cerr << "MyLogger Error: Exception during stream log commit: " << e.what() << std::endl;
					}
					catch (...) {
						std::cerr << "MyLogger Error: Unknown exception during stream log commit." << std::endl;
					}
				}
			}
		}

		template<typename T>
		LogStream& operator<<(const T& value) {
			if (is_enabled_) { buffer_ << value; }
			return *this;
		}

		// Handle stream manipulators like std::endl
		typedef std::ostream& (*StandardEndLine)(std::ostream&);
		LogStream& operator<<(StandardEndLine manip) {
			if (is_enabled_) { manip(buffer_); }
			return *this;
		}

		// Disable copy and assignment
		LogStream(const LogStream&) = delete;
		LogStream& operator=(const LogStream&) = delete;
	};

	// --- 移除 format_message_fmt_style_variadic ---

} // namespace MyLoggerInternal


// 使用 __func__ (C++11) 或 __FUNCTION__ (编译器扩展)
#ifndef __func__
#ifdef _MSC_VER
#define __func__ __FUNCTION__
#else
#define __func__ __func__ // Standard C++11
#endif
#endif

// --- 定义流式日志宏 (保持不变) ---
#define LOG_INFO() \
    MyLoggerInternal::LogStream(LogLevel::Info, MyLoggerInternal::LogTarget::FileConsole, __FILE__, __LINE__, __func__)
#define LOG_WARN() \
    MyLoggerInternal::LogStream(LogLevel::Warn, MyLoggerInternal::LogTarget::FileConsole, __FILE__, __LINE__, __func__)
#define LOG_ERROR() \
    MyLoggerInternal::LogStream(LogLevel::Error, MyLoggerInternal::LogTarget::FileConsole, __FILE__, __LINE__, __func__)
#define LOG_CRITICAL() \
    MyLoggerInternal::LogStream(LogLevel::Critical, MyLoggerInternal::LogTarget::FileConsole, __FILE__, __LINE__, __func__)

#ifdef QT_CORE_LIB
#define QT_INFO() \
    MyLoggerInternal::LogStream(LogLevel::Info, MyLoggerInternal::LogTarget::QtOnly, __FILE__, __LINE__, __func__)
#define QT_WARN() \
    MyLoggerInternal::LogStream(LogLevel::Warn, MyLoggerInternal::LogTarget::QtOnly, __FILE__, __LINE__, __func__)
#define QT_ERROR() \
    MyLoggerInternal::LogStream(LogLevel::Error, MyLoggerInternal::LogTarget::QtOnly, __FILE__, __LINE__, __func__)
#define QT_CRITICAL() \
    MyLoggerInternal::LogStream(LogLevel::Critical, MyLoggerInternal::LogTarget::QtOnly, __FILE__, __LINE__, __func__)

#define LOG_BOTH_INFO() \
    MyLoggerInternal::LogStream(LogLevel::Info, MyLoggerInternal::LogTarget::Both, __FILE__, __LINE__, __func__)
#define LOG_BOTH_WARN() \
    MyLoggerInternal::LogStream(LogLevel::Warn, MyLoggerInternal::LogTarget::Both, __FILE__, __LINE__, __func__)
#define LOG_BOTH_ERROR() \
    MyLoggerInternal::LogStream(LogLevel::Error, MyLoggerInternal::LogTarget::Both, __FILE__, __LINE__, __func__)
#define LOG_BOTH_CRITICAL() \
    MyLoggerInternal::LogStream(LogLevel::Critical, MyLoggerInternal::LogTarget::Both, __FILE__, __LINE__, __func__)
#endif // QT_CORE_LIB


// --- 定义 fmt 风格日志宏 (新 - 使用 fmt::format) ---
// 使用 FMT_STRING() 包装格式字符串以启用编译时检查 (需要 {fmt} v7+ 或 spdlog v1.6+)
#define LOG_INFO_FMT(fmt_str, ...) \
    do { \
        if (MyLogger::getInstance().isLoggingEnabled()) { \
            try { \
                MyLogger::getInstance().info(__FILE__, __LINE__, __func__, \
                    fmt::format(FMT_STRING(fmt_str), ##__VA_ARGS__)); \
            } catch (const std::exception& e) { \
                std::cerr << "MyLogger FMT Error: " << e.what() << " in " << __FILE__ << ":" << __LINE__ << std::endl; \
            } catch (...) { \
                std::cerr << "MyLogger FMT Error: Unknown formatting error in " << __FILE__ << ":" << __LINE__ << std::endl; \
            } \
        } \
    } while(0)

#define LOG_WARN_FMT(fmt_str, ...) \
    do { \
        if (MyLogger::getInstance().isLoggingEnabled()) { \
            try { \
                MyLogger::getInstance().warn(__FILE__, __LINE__, __func__, \
                    fmt::format(FMT_STRING(fmt_str), ##__VA_ARGS__)); \
            } catch (const std::exception& e) { \
                std::cerr << "MyLogger FMT Error: " << e.what() << " in " << __FILE__ << ":" << __LINE__ << std::endl; \
            } catch (...) { \
                std::cerr << "MyLogger FMT Error: Unknown formatting error in " << __FILE__ << ":" << __LINE__ << std::endl; \
            } \
        } \
    } while(0)

#define LOG_ERROR_FMT(fmt_str, ...) \
    do { \
        if (MyLogger::getInstance().isLoggingEnabled()) { \
            try { \
                MyLogger::getInstance().error(__FILE__, __LINE__, __func__, \
                    fmt::format(FMT_STRING(fmt_str), ##__VA_ARGS__)); \
            } catch (const std::exception& e) { \
                std::cerr << "MyLogger FMT Error: " << e.what() << " in " << __FILE__ << ":" << __LINE__ << std::endl; \
            } catch (...) { \
                std::cerr << "MyLogger FMT Error: Unknown formatting error in " << __FILE__ << ":" << __LINE__ << std::endl; \
            } \
        } \
    } while(0)

#define LOG_CRITICAL_FMT(fmt_str, ...) \
    do { \
        if (MyLogger::getInstance().isLoggingEnabled()) { \
            try { \
                MyLogger::getInstance().critical(__FILE__, __LINE__, __func__, \
                    fmt::format(FMT_STRING(fmt_str), ##__VA_ARGS__)); \
            } catch (const std::exception& e) { \
                std::cerr << "MyLogger FMT Error: " << e.what() << " in " << __FILE__ << ":" << __LINE__ << std::endl; \
            } catch (...) { \
                std::cerr << "MyLogger FMT Error: Unknown formatting error in " << __FILE__ << ":" << __LINE__ << std::endl; \
            } \
        } \
    } while(0)

#ifdef QT_CORE_LIB
#define QT_INFO_FMT(fmt_str, ...) \
    do { \
        if (MyLogger::getInstance().isLoggingEnabled()) { \
            try { \
                MyLogger::getInstance().qt_info(__FILE__, __LINE__, __func__, \
                    fmt::format(FMT_STRING(fmt_str), ##__VA_ARGS__)); \
            } catch (const std::exception& e) { \
                std::cerr << "MyLogger FMT Error: " << e.what() << " in " << __FILE__ << ":" << __LINE__ << std::endl; \
            } catch (...) { \
                std::cerr << "MyLogger FMT Error: Unknown formatting error in " << __FILE__ << ":" << __LINE__ << std::endl; \
            } \
        } \
    } while(0)

#define QT_WARN_FMT(fmt_str, ...) \
    do { \
        if (MyLogger::getInstance().isLoggingEnabled()) { \
            try { \
                MyLogger::getInstance().qt_warn(__FILE__, __LINE__, __func__, \
                    fmt::format(FMT_STRING(fmt_str), ##__VA_ARGS__)); \
            } catch (const std::exception& e) { \
                std::cerr << "MyLogger FMT Error: " << e.what() << " in " << __FILE__ << ":" << __LINE__ << std::endl; \
            } catch (...) { \
                std::cerr << "MyLogger FMT Error: Unknown formatting error in " << __FILE__ << ":" << __LINE__ << std::endl; \
            } \
        } \
    } while(0)

#define QT_ERROR_FMT(fmt_str, ...) \
    do { \
        if (MyLogger::getInstance().isLoggingEnabled()) { \
            try { \
                MyLogger::getInstance().qt_error(__FILE__, __LINE__, __func__, \
                    fmt::format(FMT_STRING(fmt_str), ##__VA_ARGS__)); \
            } catch (const std::exception& e) { \
                std::cerr << "MyLogger FMT Error: " << e.what() << " in " << __FILE__ << ":" << __LINE__ << std::endl; \
            } catch (...) { \
                std::cerr << "MyLogger FMT Error: Unknown formatting error in " << __FILE__ << ":" << __LINE__ << std::endl; \
            } \
        } \
    } while(0)

#define QT_CRITICAL_FMT(fmt_str, ...) \
    do { \
        if (MyLogger::getInstance().isLoggingEnabled()) { \
            try { \
                MyLogger::getInstance().qt_critical(__FILE__, __LINE__, __func__, \
                    fmt::format(FMT_STRING(fmt_str), ##__VA_ARGS__)); \
            } catch (const std::exception& e) { \
                std::cerr << "MyLogger FMT Error: " << e.what() << " in " << __FILE__ << ":" << __LINE__ << std::endl; \
            } catch (...) { \
                std::cerr << "MyLogger FMT Error: Unknown formatting error in " << __FILE__ << ":" << __LINE__ << std::endl; \
            } \
        } \
    } while(0)

#define LOG_BOTH_INFO_FMT(fmt_str, ...) \
    do { \
        if (MyLogger::getInstance().isLoggingEnabled()) { \
            try { \
                MyLogger::getInstance().both_info(__FILE__, __LINE__, __func__, \
                    fmt::format(FMT_STRING(fmt_str), ##__VA_ARGS__)); \
            } catch (const std::exception& e) { \
                std::cerr << "MyLogger FMT Error: " << e.what() << " in " << __FILE__ << ":" << __LINE__ << std::endl; \
            } catch (...) { \
                std::cerr << "MyLogger FMT Error: Unknown formatting error in " << __FILE__ << ":" << __LINE__ << std::endl; \
            } \
        } \
    } while(0)

#define LOG_BOTH_WARN_FMT(fmt_str, ...) \
    do { \
        if (MyLogger::getInstance().isLoggingEnabled()) { \
            try { \
                MyLogger::getInstance().both_warn(__FILE__, __LINE__, __func__, \
                    fmt::format(FMT_STRING(fmt_str), ##__VA_ARGS__)); \
            } catch (const std::exception& e) { \
                std::cerr << "MyLogger FMT Error: " << e.what() << " in " << __FILE__ << ":" << __LINE__ << std::endl; \
            } catch (...) { \
                std::cerr << "MyLogger FMT Error: Unknown formatting error in " << __FILE__ << ":" << __LINE__ << std::endl; \
            } \
        } \
    } while(0)

#define LOG_BOTH_ERROR_FMT(fmt_str, ...) \
    do { \
        if (MyLogger::getInstance().isLoggingEnabled()) { \
            try { \
                MyLogger::getInstance().both_error(__FILE__, __LINE__, __func__, \
                    fmt::format(FMT_STRING(fmt_str), ##__VA_ARGS__)); \
            } catch (const std::exception& e) { \
                std::cerr << "MyLogger FMT Error: " << e.what() << " in " << __FILE__ << ":" << __LINE__ << std::endl; \
            } catch (...) { \
                std::cerr << "MyLogger FMT Error: Unknown formatting error in " << __FILE__ << ":" << __LINE__ << std::endl; \
            } \
        } \
    } while(0)

#define LOG_BOTH_CRITICAL_FMT(fmt_str, ...) \
    do { \
        if (MyLogger::getInstance().isLoggingEnabled()) { \
            try { \
                MyLogger::getInstance().both_critical(__FILE__, __LINE__, __func__, \
                    fmt::format(FMT_STRING(fmt_str), ##__VA_ARGS__)); \
            } catch (const std::exception& e) { \
                std::cerr << "MyLogger FMT Error: " << e.what() << " in " << __FILE__ << ":" << __LINE__ << std::endl; \
            } catch (...) { \
                std::cerr << "MyLogger FMT Error: Unknown formatting error in " << __FILE__ << ":" << __LINE__ << std::endl; \
            } \
        } \
    } while(0)

#endif // QT_CORE_LIB


#endif // MYLOGGER_H