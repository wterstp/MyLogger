// MyLogger.h
#ifndef MYLOGGER_H
#define MYLOGGER_H

// --- DLL Export/Import Macros ---
#ifdef MYLOGGER_EXPORTS // Defined by the DLL project during build
#define MYLOGGER_API __declspec(dllexport)
#else // Defined by projects using the DLL
#define MYLOGGER_API __declspec(dllimport)
#endif

// --- Standard Library Includes ---
#include <string>    // For std::string used in interfaces and macros
#include <memory>    // For std::unique_ptr (Pimpl)
#include <iostream>  // For std::cerr used in macro error handling
#include <exception> // For std::exception used in macro error handling

// --- Include for fmt-style macros ---
// Users of the DLL need access to fmt::format at compile time via these macros.
// Ensure the user's project includes spdlog correctly, or provide fmt headers.
// We include the necessary part of fmt directly for the macros.
// This assumes spdlog (which bundles fmt) is correctly set up in the include paths.
#include <spdlog/fmt/fmt.h> // For fmt::format and FMT_STRING

// --- Qt Forward Declarations and Includes (Conditional) ---
#ifdef QT_CORE_LIB
// Forward declare Qt classes used in the public interface
class QTextBrowser;
class QTextEdit;
// QMutex is used internally by MyLoggerImpl, no need to forward declare for public API
// Include necessary Qt headers for types used in the public interface or macros
#include <QString>   // Although not directly in API, Qt sinks might use it implicitly
#include <QtGlobal>  // For Q_OS_* macros or other Qt utilities if needed
#endif

// --- Log Level Enum ---
// Defines the severity levels for logging messages.
enum class LogLevel {
	Trace,    // Detailed diagnostic information
	Debug,    // Information useful for debugging
	Info,     // General operational information
	Warn,     // Potential issues or unusual situations
	Error,    // Errors that prevent specific operations but not application failure
	Critical, // Severe errors causing application failure
	Off       // Disable logging
};

// --- Forward Declaration for Pimpl ---
// Hides the implementation details from the header file.
class MyLoggerImpl;

// --- MyLogger Class Definition ---
// Singleton class providing the logging interface.
class MYLOGGER_API MyLogger
{
private:
	std::unique_ptr<MyLoggerImpl> pimpl; // Pointer to implementation
	bool loggingEnabled;                 // Master switch for logging

	// Private constructor and deleted copy operations enforce Singleton pattern
	MyLogger();
	MyLogger(const MyLogger&) = delete;
	MyLogger& operator=(const MyLogger&) = delete;

public:
	// Get the single instance of the logger
	static MyLogger& getInstance();

	// Destructor (defined in cpp, uses default unique_ptr deletion)
	~MyLogger();

	// Enable or disable logging globally
	void setLoggingEnabled(bool enabled);

	// Check if logging is currently enabled
	bool isLoggingEnabled() const;

#ifdef QT_CORE_LIB
	// Bind a QTextBrowser widget for displaying Qt logs
	void bindQtWidget(QTextBrowser* textBrowser);

	// Bind a QTextEdit widget for displaying Qt logs
	void bindQtWidget(QTextEdit* textEdit);
#endif // QT_CORE_LIB

	// --- Internal Logging Methods (Called by Macros) ---
	// These are the non-template functions exported by the DLL.
	// They receive the pre-formatted message string.

	// Log to file/console sink
	void log(LogLevel level, const char* file, int line, const char* function, const std::string& message);
	void info(const char* file, int line, const char* function, const std::string& message);
	void warn(const char* file, int line, const char* function, const std::string& message);
	void error(const char* file, int line, const char* function, const std::string& message);
	void critical(const char* file, int line, const char* function, const std::string& message);

#ifdef QT_CORE_LIB
	// Log only to Qt sink
	void qt_log(LogLevel level, const char* file, int line, const char* function, const std::string& message);
	void qt_info(const char* file, int line, const char* function, const std::string& message);
	void qt_warn(const char* file, int line, const char* function, const std::string& message);
	void qt_error(const char* file, int line, const char* function, const std::string& message);
	void qt_critical(const char* file, int line, const char* function, const std::string& message);

	// Log to both file/console and Qt sinks
	void both_log(LogLevel level, const char* file, int line, const char* function, const std::string& message);
	void both_info(const char* file, int line, const char* function, const std::string& message);
	void both_warn(const char* file, int line, const char* function, const std::string& message);
	void both_error(const char* file, int line, const char* function, const std::string& message);
	void both_critical(const char* file, int line, const char* function, const std::string& message);
#endif // QT_CORE_LIB

private:
	// Pimpl implementation details are hidden in the .cpp file
};


// --- Function Name Macro ---
// Define __func__ if not available (e.g., older MSVC)
#ifndef __func__
#ifdef _MSC_VER
#define __func__ __FUNCTION__
#else
// Assume C++11 __func__ or compatible compiler extension
#define __func__ __func__
#endif
#endif

// --- fmt-Style Logging Macros ---
// These macros provide a convenient way to log messages using fmt::format syntax.
// They capture source location information (__FILE__, __LINE__, __func__).
// They check if logging is enabled before formatting and calling the logger.
// Error handling for fmt::format exceptions is included.

// --- File/Console Logging Macros ---
#define LOG_INFO_FMT(fmt_str, ...) \
    do { \
        if (MyLogger::getInstance().isLoggingEnabled()) { \
            try { \
                /* Format the message using fmt::format */ \
                std::string formatted_msg = fmt::format(FMT_STRING(fmt_str), ##__VA_ARGS__); \
                /* Call the logger's info method */ \
                MyLogger::getInstance().info(__FILE__, __LINE__, __func__, formatted_msg); \
            } catch (const std::exception& e) { \
                /* Log formatting errors to standard error */ \
                std::cerr << "MyLogger FMT Error (LOG_INFO_FMT): " << e.what() << " in " << __FILE__ << ":" << __LINE__ << std::endl; \
            } catch (...) { \
                std::cerr << "MyLogger FMT Error (LOG_INFO_FMT): Unknown formatting error in " << __FILE__ << ":" << __LINE__ << std::endl; \
            } \
        } \
    } while(0) // do-while(0) idiom for safe macro usage

#define LOG_WARN_FMT(fmt_str, ...) \
    do { \
        if (MyLogger::getInstance().isLoggingEnabled()) { \
            try { \
                std::string formatted_msg = fmt::format(FMT_STRING(fmt_str), ##__VA_ARGS__); \
                MyLogger::getInstance().warn(__FILE__, __LINE__, __func__, formatted_msg); \
            } catch (const std::exception& e) { \
                std::cerr << "MyLogger FMT Error (LOG_WARN_FMT): " << e.what() << " in " << __FILE__ << ":" << __LINE__ << std::endl; \
            } catch (...) { \
                std::cerr << "MyLogger FMT Error (LOG_WARN_FMT): Unknown formatting error in " << __FILE__ << ":" << __LINE__ << std::endl; \
            } \
        } \
    } while(0)

#define LOG_ERROR_FMT(fmt_str, ...) \
    do { \
        if (MyLogger::getInstance().isLoggingEnabled()) { \
            try { \
                std::string formatted_msg = fmt::format(FMT_STRING(fmt_str), ##__VA_ARGS__); \
                MyLogger::getInstance().error(__FILE__, __LINE__, __func__, formatted_msg); \
            } catch (const std::exception& e) { \
                std::cerr << "MyLogger FMT Error (LOG_ERROR_FMT): " << e.what() << " in " << __FILE__ << ":" << __LINE__ << std::endl; \
            } catch (...) { \
                std::cerr << "MyLogger FMT Error (LOG_ERROR_FMT): Unknown formatting error in " << __FILE__ << ":" << __LINE__ << std::endl; \
            } \
        } \
    } while(0)

#define LOG_CRITICAL_FMT(fmt_str, ...) \
    do { \
        if (MyLogger::getInstance().isLoggingEnabled()) { \
            try { \
                std::string formatted_msg = fmt::format(FMT_STRING(fmt_str), ##__VA_ARGS__); \
                MyLogger::getInstance().critical(__FILE__, __LINE__, __func__, formatted_msg); \
            } catch (const std::exception& e) { \
                std::cerr << "MyLogger FMT Error (LOG_CRITICAL_FMT): " << e.what() << " in " << __FILE__ << ":" << __LINE__ << std::endl; \
            } catch (...) { \
                std::cerr << "MyLogger FMT Error (LOG_CRITICAL_FMT): Unknown formatting error in " << __FILE__ << ":" << __LINE__ << std::endl; \
            } \
        } \
    } while(0)


// --- Qt-Only Logging Macros ---
#ifdef QT_CORE_LIB
#define QT_INFO_FMT(fmt_str, ...) \
    do { \
        if (MyLogger::getInstance().isLoggingEnabled()) { \
            try { \
                std::string formatted_msg = fmt::format(FMT_STRING(fmt_str), ##__VA_ARGS__); \
                MyLogger::getInstance().qt_info(__FILE__, __LINE__, __func__, formatted_msg); \
            } catch (const std::exception& e) { \
                std::cerr << "MyLogger FMT Error (QT_INFO_FMT): " << e.what() << " in " << __FILE__ << ":" << __LINE__ << std::endl; \
            } catch (...) { \
                std::cerr << "MyLogger FMT Error (QT_INFO_FMT): Unknown formatting error in " << __FILE__ << ":" << __LINE__ << std::endl; \
            } \
        } \
    } while(0)

#define QT_WARN_FMT(fmt_str, ...) \
    do { \
        if (MyLogger::getInstance().isLoggingEnabled()) { \
            try { \
                std::string formatted_msg = fmt::format(FMT_STRING(fmt_str), ##__VA_ARGS__); \
                MyLogger::getInstance().qt_warn(__FILE__, __LINE__, __func__, formatted_msg); \
            } catch (const std::exception& e) { \
                std::cerr << "MyLogger FMT Error (QT_WARN_FMT): " << e.what() << " in " << __FILE__ << ":" << __LINE__ << std::endl; \
            } catch (...) { \
                std::cerr << "MyLogger FMT Error (QT_WARN_FMT): Unknown formatting error in " << __FILE__ << ":" << __LINE__ << std::endl; \
            } \
        } \
    } while(0)

#define QT_ERROR_FMT(fmt_str, ...) \
    do { \
        if (MyLogger::getInstance().isLoggingEnabled()) { \
            try { \
                std::string formatted_msg = fmt::format(FMT_STRING(fmt_str), ##__VA_ARGS__); \
                MyLogger::getInstance().qt_error(__FILE__, __LINE__, __func__, formatted_msg); \
            } catch (const std::exception& e) { \
                std::cerr << "MyLogger FMT Error (QT_ERROR_FMT): " << e.what() << " in " << __FILE__ << ":" << __LINE__ << std::endl; \
            } catch (...) { \
                std::cerr << "MyLogger FMT Error (QT_ERROR_FMT): Unknown formatting error in " << __FILE__ << ":" << __LINE__ << std::endl; \
            } \
        } \
    } while(0)

#define QT_CRITICAL_FMT(fmt_str, ...) \
    do { \
        if (MyLogger::getInstance().isLoggingEnabled()) { \
            try { \
                std::string formatted_msg = fmt::format(FMT_STRING(fmt_str), ##__VA_ARGS__); \
                MyLogger::getInstance().qt_critical(__FILE__, __LINE__, __func__, formatted_msg); \
            } catch (const std::exception& e) { \
                std::cerr << "MyLogger FMT Error (QT_CRITICAL_FMT): " << e.what() << " in " << __FILE__ << ":" << __LINE__ << std::endl; \
            } catch (...) { \
                std::cerr << "MyLogger FMT Error (QT_CRITICAL_FMT): Unknown formatting error in " << __FILE__ << ":" << __LINE__ << std::endl; \
            } \
        } \
    } while(0)

// --- Log to Both File/Console and Qt Macros ---
#define LOG_BOTH_INFO_FMT(fmt_str, ...) \
    do { \
        if (MyLogger::getInstance().isLoggingEnabled()) { \
            try { \
                std::string formatted_msg = fmt::format(FMT_STRING(fmt_str), ##__VA_ARGS__); \
                MyLogger::getInstance().both_info(__FILE__, __LINE__, __func__, formatted_msg); \
            } catch (const std::exception& e) { \
                std::cerr << "MyLogger FMT Error (LOG_BOTH_INFO_FMT): " << e.what() << " in " << __FILE__ << ":" << __LINE__ << std::endl; \
            } catch (...) { \
                std::cerr << "MyLogger FMT Error (LOG_BOTH_INFO_FMT): Unknown formatting error in " << __FILE__ << ":" << __LINE__ << std::endl; \
            } \
        } \
    } while(0)

#define LOG_BOTH_WARN_FMT(fmt_str, ...) \
    do { \
        if (MyLogger::getInstance().isLoggingEnabled()) { \
            try { \
                std::string formatted_msg = fmt::format(FMT_STRING(fmt_str), ##__VA_ARGS__); \
                MyLogger::getInstance().both_warn(__FILE__, __LINE__, __func__, formatted_msg); \
            } catch (const std::exception& e) { \
                std::cerr << "MyLogger FMT Error (LOG_BOTH_WARN_FMT): " << e.what() << " in " << __FILE__ << ":" << __LINE__ << std::endl; \
            } catch (...) { \
                std::cerr << "MyLogger FMT Error (LOG_BOTH_WARN_FMT): Unknown formatting error in " << __FILE__ << ":" << __LINE__ << std::endl; \
            } \
        } \
    } while(0)

#define LOG_BOTH_ERROR_FMT(fmt_str, ...) \
    do { \
        if (MyLogger::getInstance().isLoggingEnabled()) { \
            try { \
                std::string formatted_msg = fmt::format(FMT_STRING(fmt_str), ##__VA_ARGS__); \
                MyLogger::getInstance().both_error(__FILE__, __LINE__, __func__, formatted_msg); \
            } catch (const std::exception& e) { \
                std::cerr << "MyLogger FMT Error (LOG_BOTH_ERROR_FMT): " << e.what() << " in " << __FILE__ << ":" << __LINE__ << std::endl; \
            } catch (...) { \
                std::cerr << "MyLogger FMT Error (LOG_BOTH_ERROR_FMT): Unknown formatting error in " << __FILE__ << ":" << __LINE__ << std::endl; \
            } \
        } \
    } while(0)

#define LOG_BOTH_CRITICAL_FMT(fmt_str, ...) \
    do { \
        if (MyLogger::getInstance().isLoggingEnabled()) { \
            try { \
                std::string formatted_msg = fmt::format(FMT_STRING(fmt_str), ##__VA_ARGS__); \
                MyLogger::getInstance().both_critical(__FILE__, __LINE__, __func__, formatted_msg); \
            } catch (const std::exception& e) { \
                std::cerr << "MyLogger FMT Error (LOG_BOTH_CRITICAL_FMT): " << e.what() << " in " << __FILE__ << ":" << __LINE__ << std::endl; \
            } catch (...) { \
                std::cerr << "MyLogger FMT Error (LOG_BOTH_CRITICAL_FMT): Unknown formatting error in " << __FILE__ << ":" << __LINE__ << std::endl; \
            } \
        } \
    } while(0)

#endif // QT_CORE_LIB


#endif // MYLOGGER_H