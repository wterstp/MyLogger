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
#include <sstream>   // For std::ostringstream (needed in the header for LogStream)
#include <iostream>  // For std::cerr in LogStream error handling
#include <exception> // For std::exception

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

// --- 新增：定义日志目标枚举 ---
namespace MyLoggerInternal {
	enum class LogTarget {
		FileConsole, // 对应 MyLogger::log
#ifdef QT_CORE_LIB
		QtOnly,      // 对应 MyLogger::qt_log
		Both         // 对应 MyLogger::both_log
#endif
	};
} // namespace MyLoggerInternal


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

	// --- 公共日志接口，接收最终的字符串 ---
	// 这些接口将被 LogStream 的析构函数根据 LogTarget 调用
	void log(LogLevel level, const char* file, int line, const char* function, const std::string& message);
#ifdef QT_CORE_LIB
	void qt_log(LogLevel level, const char* file, int line, const char* function, const std::string& message);
	void both_log(LogLevel level, const char* file, int line, const char* function, const std::string& message);
#endif

	// 保留特定级别的接口，如果 LogStream 内部或其他地方需要调用
	// (虽然 LogStream 现在直接调用 log/qt_log/both_log)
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


// --- 修改后的流式日志实现 ---
namespace MyLoggerInternal {

	// LogStream 类现在需要知道日志目标
	class LogStream {
	private:
		std::ostringstream buffer_{};
		LogLevel level_;
		LogTarget target_; // <-- 新增：日志目标
		const char* file_;
		int line_;
		const char* func_;
		bool is_enabled_;

	public:
		// 构造函数：接收日志目标
		LogStream(LogLevel level, LogTarget target, const char* file, int line, const char* func)
			: level_(level), target_(target), file_(file), line_(line), func_(func),
			is_enabled_(MyLogger::getInstance().isLoggingEnabled())
		{
		}

		// 析构函数：根据 target_ 调用正确的 MyLogger 方法
		~LogStream() {
			if (is_enabled_) {
				std::string message = buffer_.str();
				if (!message.empty()) {
					try {
						// 根据目标分发日志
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
							// default: // Optional: handle unexpected target?
								// std::cerr << "MyLogger Error: Invalid log target specified." << std::endl;
								// break;
						}
					}
					catch (const std::exception& e) {
						std::cerr << "MyLogger Error: Exception during stream log commit: " << e.what() << std::endl;
					}
					catch (...) {
						std::cerr << "MyLogger Error: Unknown exception during stream log commit." << std::endl;
					}
				}
			}
		}

		// operator<< 保持不变
		template<typename T>
		LogStream& operator<<(const T& value) {
			if (is_enabled_) {
				buffer_ << value;
			}
			return *this;
		}

		// 处理流操纵符的 operator<< 保持不变
		typedef std::ostream& (*StandardEndLine)(std::ostream&);
		LogStream& operator<<(StandardEndLine manip) {
			if (is_enabled_) {
				manip(buffer_);
			}
			return *this;
		}

		LogStream(const LogStream&) = delete;
		LogStream& operator=(const LogStream&) = delete;
	};

} // namespace MyLoggerInternal


// 使用 __func__ (C++11) 或 __FUNCTION__ (编译器扩展)
#ifndef __func__
#define __func__ __FUNCTION__
#endif

// --- 重新定义日志宏以使用 LogStream 和 LogTarget ---
#define LOG_INFO() \
    MyLoggerInternal::LogStream(LogLevel::Info, MyLoggerInternal::LogTarget::FileConsole, __FILE__, __LINE__, __func__)
#define LOG_WARN() \
    MyLoggerInternal::LogStream(LogLevel::Warn, MyLoggerInternal::LogTarget::FileConsole, __FILE__, __LINE__, __func__)
#define LOG_ERROR() \
    MyLoggerInternal::LogStream(LogLevel::Error, MyLoggerInternal::LogTarget::FileConsole, __FILE__, __LINE__, __func__)
#define LOG_CRITICAL() \
    MyLoggerInternal::LogStream(LogLevel::Critical, MyLoggerInternal::LogTarget::FileConsole, __FILE__, __LINE__, __func__)

// Qt 和 Both 宏仅在 QT_CORE_LIB 定义时有效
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


#endif // MYLOGGER_H