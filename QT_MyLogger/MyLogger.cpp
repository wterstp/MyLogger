// MyLogger.cpp
#define MYLOGGER_EXPORTS // 定义这个宏来导出符号

#include "include\MyLogger.h" // 公共头文件

// --- 实现细节 ---
#define _CRT_SECURE_NO_WARNINGS
#define _SCL_SECURE_NO_WARNINGS

// spdlog 包含了 fmtlib
#include <spdlog/spdlog.h> // 主要的 spdlog 头文件
#include <spdlog/sinks/stdout_color_sinks.h>
#include <spdlog/sinks/rotating_file_sink.h>

// !!! --- 不再需要在 .cpp 中包含 fmt/fmt.h 来实现 format_message_va --- !!!
// 但 spdlog 内部仍然使用它

#ifdef QT_CORE_LIB
#include <spdlog/sinks/qt_sinks.h>
#include <QTextBrowser>
#include <QTextEdit>
#include <QMutex>
#include <QMutexLocker>
#endif

#include <windows.h>
#include <pathcch.h>
#pragma comment(lib, "Pathcch.lib")
#include <vector>
#include <algorithm>
#include <chrono>
#include <ctime>
#include <filesystem>
#include <iostream>
#include <mutex>
// #include <cstdarg> // 不再直接需要，因为格式化移到了头文件

static int MAXFILES = 10;

// --- MyLoggerImpl 类定义 (保持不变) ---
class MyLoggerImpl {
	// ... (成员变量和大部分方法保持不变) ...
public:
	std::shared_ptr<spdlog::logger> file_logger; // 用于文件和控制台
#ifdef QT_CORE_LIB
	std::shared_ptr<spdlog::logger> qt_logger;   // 用于 Qt 控件
	std::shared_ptr<spdlog::sinks::qt_sink_mt> qt_sink;
	QMutex qt_mutex; // 保护 Qt 控件的线程安全 (用于 qt_logger)
	QTextBrowser* bound_browser = nullptr;
	QTextEdit* bound_edit = nullptr;
#endif
	std::recursive_mutex init_mutex; // 用于保护初始化过程

	MyLoggerImpl() = default;

	~MyLoggerImpl() {
		// 在析构时 flush 和 shutdown spdlog
		try {
			if (file_logger) file_logger->flush();
#ifdef QT_CORE_LIB
			if (qt_logger) qt_logger->flush();
#endif
			spdlog::shutdown(); // 关闭 spdlog，释放资源
		}
		catch (const spdlog::spdlog_ex& ex) {
			std::cerr << "MyLogger Error (spdlog): Exception during shutdown: " << ex.what() << std::endl;
		}
		catch (const std::exception& ex) {
			std::cerr << "MyLogger Error: Exception during shutdown: " << ex.what() << std::endl;
		}
		catch (...) {
			std::cerr << "MyLogger Error: Unknown exception during shutdown." << std::endl;
		}
	}


	// 将我们自定义的 enum 转换为 spdlog level enum
	static spdlog::level::level_enum fromLogLevel(LogLevel level) {
		switch (level) {
		case LogLevel::Trace:    return spdlog::level::trace;
		case LogLevel::Debug:    return spdlog::level::debug;
		case LogLevel::Info:     return spdlog::level::info;
		case LogLevel::Warn:     return spdlog::level::warn;
		case LogLevel::Error:    return spdlog::level::err;
		case LogLevel::Critical: return spdlog::level::critical;
		case LogLevel::Off:      return spdlog::level::off;
		default:                 return spdlog::level::info; // Default
		}
	}


	void ensureFileLoggerInitialized() {
		std::lock_guard<std::recursive_mutex> lock(init_mutex);
		if (!file_logger) {
			try {
				std::string logDir = createLogDirectory();
				if (logDir.empty()) {
					std::cerr << "MyLogger Error: Could not create or access log directory." << std::endl;
					return; // Or throw an exception
				}

				auto now = std::chrono::system_clock::now();
				std::time_t now_c = std::chrono::system_clock::to_time_t(now);
				std::tm now_tm;
				localtime_s(&now_tm, &now_c); // Use safer localtime_s on Windows
				char dateStr[20];
				std::strftime(dateStr, sizeof(dateStr), "%Y-%m-%d", &now_tm);
				std::string fileName = logDir + "\\log_" + dateStr + ".txt";

				// 创建 rotating_file_sink
				auto file_sink = std::make_shared<spdlog::sinks::rotating_file_sink_mt>(fileName, 1048576 * 10, MAXFILES);
				file_sink->set_level(spdlog::level::trace);
				file_sink->set_pattern("[%Y-%m-%d %H:%M:%S.%e] [%^%l%$] [%s:%# %!] %v");

				// 创建 console_sink
				auto console_sink = std::make_shared<spdlog::sinks::stdout_color_sink_mt>();
				console_sink->set_level(spdlog::level::trace);
				console_sink->set_pattern("[%Y-%m-%d %H:%M:%S.%e] [%^%l%$] [%s:%# %!] %v");

				// 组合 sinks
				std::vector<spdlog::sink_ptr> sinks{ console_sink, file_sink };
				file_logger = std::make_shared<spdlog::logger>("file_logger", sinks.begin(), sinks.end());
				file_logger->flush_on(spdlog::level::warn);
				spdlog::register_logger(file_logger);
				spdlog::flush_every(std::chrono::seconds(5));

			}
			catch (const spdlog::spdlog_ex& ex) {
				std::cerr << "MyLogger Error (spdlog): Failed to initialize file logger: " << ex.what() << std::endl;
			}
			catch (const std::exception& ex) {
				std::cerr << "MyLogger Error: Failed to initialize file logger: " << ex.what() << std::endl;
			}
			catch (...) {
				std::cerr << "MyLogger Error: Unknown error during file logger initialization." << std::endl;
			}
		}
	}

#ifdef QT_CORE_LIB
	void ensureQtLoggerInitialized() {
		std::lock_guard<std::recursive_mutex> lock(init_mutex);
		if (!qt_logger && (bound_browser || bound_edit)) {
			try {
				// Create Qt Sink based on bound widget
				if (bound_browser) {
					qt_sink = std::make_shared<spdlog::sinks::qt_sink_mt>(bound_browser, "append");
				}
				else if (bound_edit) {
					qt_sink = std::make_shared<spdlog::sinks::qt_sink_mt>(bound_edit, "appendPlainText");
				}
				else {
					return; // No widget bound
				}

				qt_sink->set_level(spdlog::level::trace);
				qt_sink->set_pattern("[%Y-%m-%d %H:%M:%S] [%^%l%$] %v");

				std::vector<spdlog::sink_ptr> sinks{ qt_sink };
				qt_logger = std::make_shared<spdlog::logger>("qt_logger", sinks.begin(), sinks.end());
				qt_logger->flush_on(spdlog::level::warn);
				spdlog::register_logger(qt_logger); // Register

			}
			catch (const spdlog::spdlog_ex& ex) {
				std::cerr << "MyLogger Error (spdlog): Failed to initialize Qt logger: " << ex.what() << std::endl;
			}
			catch (const std::exception& ex) {
				std::cerr << "MyLogger Error: Failed to initialize Qt logger: " << ex.what() << std::endl;
			}
			catch (...) {
				std::cerr << "MyLogger Error: Unknown error during Qt logger initialization." << std::endl;
			}
		}
	}

	void bindQtWidgetInternal(QTextBrowser* textBrowser) {
		std::lock_guard<std::recursive_mutex> lock(init_mutex);
		bound_browser = textBrowser;
		bound_edit = nullptr;
		qt_logger.reset();
		qt_sink.reset();
		if (bound_browser) {
			ensureQtLoggerInitialized();
		}
	}

	void bindQtWidgetInternal(QTextEdit* textEdit) {
		std::lock_guard<std::recursive_mutex> lock(init_mutex);
		bound_edit = textEdit;
		bound_browser = nullptr;
		qt_logger.reset();
		qt_sink.reset();
		if (bound_edit) {
			ensureQtLoggerInitialized();
		}
	}

#endif // QT_CORE_LIB


	std::string createLogDirectory() {
		char buffer[MAX_PATH];
		if (GetModuleFileNameA(nullptr, buffer, MAX_PATH) == 0) {
			DWORD error = GetLastError();
			std::cerr << "MyLogger Error: GetModuleFileNameA failed. Error code: " << error << std::endl;
			return "";
		}

		std::string exePath = std::string(buffer);
		size_t lastSlash = exePath.find_last_of("\\/");
		if (lastSlash == std::string::npos) {
			std::cerr << "MyLogger Error: Could not determine executable directory from path: " << exePath << std::endl;
			return "";
		}
		std::string logDir = exePath.substr(0, lastSlash) + "\\logs";

		if (!manageLogFiles(logDir)) {
			std::cerr << "MyLogger Warning: Log file management failed for directory: " << logDir << std::endl;
		}

		if (CreateDirectoryA(logDir.c_str(), nullptr) || GetLastError() == ERROR_ALREADY_EXISTS) {
			return logDir;
		}
		else {
			DWORD error = GetLastError();
			std::cerr << "MyLogger Error: Failed to create log directory '" << logDir << "'. Error code: " << error << std::endl;
			return "";
		}
	}

	bool manageLogFiles(const std::string& logDir) {
		int size_needed = MultiByteToWideChar(CP_UTF8, 0, logDir.c_str(), static_cast<int>(logDir.size()), nullptr, 0);
		if (size_needed <= 0) {
			std::cerr << "MyLogger Error: MultiByteToWideChar failed to get size for log directory path. Error code: " << GetLastError() << std::endl;
			return false;
		}
		std::wstring wLogDir;
		wLogDir.resize(size_needed);
		if (MultiByteToWideChar(CP_UTF8, 0, logDir.c_str(), static_cast<int>(logDir.size()), &wLogDir[0], size_needed) == 0) {
			std::cerr << "MyLogger Error: MultiByteToWideChar failed to convert log directory path. Error code: " << GetLastError() << std::endl;
			return false;
		}

		WIN32_FIND_DATAW findFileData;
		std::wstring searchPattern = wLogDir + L"\\log_*.txt";
		HANDLE hFind = FindFirstFileW(searchPattern.c_str(), &findFileData);
		std::vector<std::pair<std::wstring, FILETIME>> files;

		if (hFind == INVALID_HANDLE_VALUE) {
			DWORD error = GetLastError();
			if (error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND) {
				return true; // OK if no files/dir
			}
			std::wcerr << L"MyLogger Warning: Could not access log directory for cleanup: " << wLogDir << L". FindFirstFileW failed. Error code: " << error << std::endl;
			return false;
		}

		bool errorDuringEnumeration = false;
		do {
			if (!(findFileData.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
				std::wstring fileName = findFileData.cFileName;
				if (fileName.rfind(L"log_", 0) == 0 && fileName.length() > 8 && fileName.substr(fileName.length() - 4) == L".txt") {
					files.emplace_back(fileName, findFileData.ftLastWriteTime);
				}
			}
		} while (FindNextFileW(hFind, &findFileData) != 0);

		DWORD dwError = GetLastError();
		FindClose(hFind);

		if (dwError != ERROR_NO_MORE_FILES) {
			std::wcerr << L"MyLogger Warning: Error occurred while enumerating log files in " << wLogDir << L". FindNextFileW failed. Error code: " << dwError << std::endl;
			errorDuringEnumeration = true;
		}

		if (files.size() > static_cast<size_t>(MAXFILES)) {
			std::sort(files.begin(), files.end(), [](const auto& a, const auto& b) {
				return CompareFileTime(&a.second, &b.second) < 0;
				});

			int filesToDelete = static_cast<int>(files.size()) - MAXFILES;
			for (int i = 0; i < filesToDelete; ++i) {
				std::wstring fullPath = wLogDir + L"\\" + files[i].first;
				if (!DeleteFileW(fullPath.c_str())) {
					DWORD deleteError = GetLastError();
					if (deleteError != ERROR_FILE_NOT_FOUND) {
						std::wcerr << L"MyLogger Warning: Failed to delete old log file: " << fullPath << L". Error code: " << deleteError << std::endl;
						errorDuringEnumeration = true;
					}
				}
			}
		}
		return !errorDuringEnumeration;
	}

	// --- Logging Methods (接收格式化好的字符串) ---
	void log(LogLevel level, const char* file, int line, const char* function, const std::string& message) {
		ensureFileLoggerInitialized();
		if (file_logger) {
			spdlog::source_loc loc{ file, line, function };
			file_logger->log(loc, fromLogLevel(level), message);
		}
	}

#ifdef QT_CORE_LIB
	void qt_log(LogLevel level, const char* file, int line, const char* function, const std::string& message) {
		ensureQtLoggerInitialized();
		if (qt_logger) {
			QMutexLocker locker(&qt_mutex);
			spdlog::source_loc loc{ file, line, function };
			qt_logger->log(loc, fromLogLevel(level), message);
		}
	}

	void both_log(LogLevel level, const char* file, int line, const char* function, const std::string& message) {
		ensureFileLoggerInitialized();
		if (file_logger) {
			spdlog::source_loc loc{ file, line, function };
			file_logger->log(loc, fromLogLevel(level), message);
		}
		qt_log(level, file, line, function, message); // qt_log handles its own locking and init check
	}
#endif // QT_CORE_LIB
};


// --- MyLogger Class Implementation (保持不变) ---
MyLogger& MyLogger::getInstance() {
	static MyLogger instance;
	return instance;
}
MyLogger::MyLogger() : pimpl(std::make_unique<MyLoggerImpl>()), loggingEnabled(false) {}
MyLogger::~MyLogger() = default;

void MyLogger::setLoggingEnabled(bool enabled) {
	loggingEnabled = enabled;
}
bool MyLogger::isLoggingEnabled() const {
	return loggingEnabled;
}

#ifdef QT_CORE_LIB
void MyLogger::bindQtWidget(QTextBrowser* textBrowser) {
	if (pimpl) pimpl->bindQtWidgetInternal(textBrowser);
}
void MyLogger::bindQtWidget(QTextEdit* textEdit) {
	if (pimpl) pimpl->bindQtWidgetInternal(textEdit);
}
#endif

// Public log methods (调用 pimpl->log/qt_log/both_log，保持不变)
void MyLogger::log(LogLevel level, const char* file, int line, const char* function, const std::string& message) {
	if (!loggingEnabled || !pimpl) return;
	pimpl->log(level, file, line, function, message);
}
void MyLogger::info(const char* file, int line, const char* function, const std::string& message) {
	log(LogLevel::Info, file, line, function, message);
}
void MyLogger::warn(const char* file, int line, const char* function, const std::string& message) {
	log(LogLevel::Warn, file, line, function, message);
}
void MyLogger::error(const char* file, int line, const char* function, const std::string& message) {
	log(LogLevel::Error, file, line, function, message);
}
void MyLogger::critical(const char* file, int line, const char* function, const std::string& message) {
	log(LogLevel::Critical, file, line, function, message);
}
#ifdef QT_CORE_LIB
void MyLogger::qt_log(LogLevel level, const char* file, int line, const char* function, const std::string& message) {
	if (!loggingEnabled || !pimpl) return;
	pimpl->qt_log(level, file, line, function, message);
}
void MyLogger::qt_info(const char* file, int line, const char* function, const std::string& message) {
	qt_log(LogLevel::Info, file, line, function, message);
}
void MyLogger::qt_warn(const char* file, int line, const char* function, const std::string& message) {
	qt_log(LogLevel::Warn, file, line, function, message);
}
void MyLogger::qt_error(const char* file, int line, const char* function, const std::string& message) {
	qt_log(LogLevel::Error, file, line, function, message);
}
void MyLogger::qt_critical(const char* file, int line, const char* function, const std::string& message) {
	qt_log(LogLevel::Critical, file, line, function, message);
}
void MyLogger::both_log(LogLevel level, const char* file, int line, const char* function, const std::string& message) {
	if (!loggingEnabled || !pimpl) return;
	pimpl->both_log(level, file, line, function, message);
}
void MyLogger::both_info(const char* file, int line, const char* function, const std::string& message) {
	both_log(LogLevel::Info, file, line, function, message);
}
void MyLogger::both_warn(const char* file, int line, const char* function, const std::string& message) {
	both_log(LogLevel::Warn, file, line, function, message);
}
void MyLogger::both_error(const char* file, int line, const char* function, const std::string& message) {
	both_log(LogLevel::Error, file, line, function, message);
}
void MyLogger::both_critical(const char* file, int line, const char* function, const std::string& message) {
	both_log(LogLevel::Critical, file, line, function, message);
}
#endif

// !!! --- 移除 MyLoggerInternal::format_message_va 的实现 --- !!!
// namespace MyLoggerInternal {
// MYLOGGER_API std::string format_message_va(const char* fmt_str, va_list args) {
//     // 实现已移至头文件中的 format_message_variadic
// }
// } // namespace MyLoggerInternal