// MyLogger.cpp
#define MYLOGGER_EXPORTS // 定义这个宏来导出符号

#include "MyLogger.h" // 公共头文件 (修改后的版本, 只含 fmt 宏)

// --- 实现细节 ---
#define _CRT_SECURE_NO_WARNINGS
#define _SCL_SECURE_NO_WARNINGS

// spdlog 包含了 fmtlib
#include <spdlog/spdlog.h> // 主要的 spdlog 头文件
#include <spdlog/sinks/stdout_color_sinks.h> // 控制台 sink
#include <spdlog/sinks/rotating_file_sink.h> // 旋转文件 sink
#include <spdlog/common.h> // For spdlog::source_loc, spdlog::level::level_enum
#include <spdlog/fmt/ostr.h> // 允许 spdlog 记录自定义类型 (如果需要的话)

#ifdef QT_CORE_LIB
#include <spdlog/sinks/qt_sinks.h> // Qt sink
#include <QTextBrowser>
#include <QTextEdit>
#include <QMutex>
#include <QMutexLocker>
#include <QString> // 可能 Qt sink 内部需要
#include <QObject> // qt_sink_mt 需要
#endif

#include <windows.h> // Windows API 用于目录和文件操作
#include <pathcch.h> // 用于路径操作 (可选，我们这里用 string 操作替代)
#pragma comment(lib, "Pathcch.lib") // 链接 Pathcch.lib

#include <vector>
#include <algorithm> // for std::sort
#include <chrono>    // for std::chrono
#include <ctime>     // for std::time_t, std::tm, std::strftime, localtime_s
#include <iostream>  // for std::cerr
#include <mutex>     // for std::recursive_mutex, std::lock_guard
#include <memory>    // for std::shared_ptr, std::make_shared, std::unique_ptr
#include <string>    // for std::string
#include <exception> // for std::exception
#include <utility>   // for std::pair

// 静态变量定义
static int MAXFILES = 10; // 最大日志文件数量

// --- MyLoggerImpl 类定义 (Pimpl 实现) ---
class MyLoggerImpl {
public:
	std::shared_ptr<spdlog::logger> file_logger; // 用于文件和控制台
#ifdef QT_CORE_LIB
	std::shared_ptr<spdlog::logger> qt_logger;   // 用于 Qt 控件
	std::shared_ptr<spdlog::sinks::qt_sink_mt> qt_sink; // Qt sink 指针
	QMutex qt_mutex; // 保护 Qt sink 访问的互斥锁
	QTextBrowser* bound_browser = nullptr; // 绑定的 QTextBrowser
	QTextEdit* bound_edit = nullptr;       // 绑定的 QTextEdit
#endif
	std::recursive_mutex init_mutex; // 用于保护初始化过程的递归互斥锁

	// 构造函数
	MyLoggerImpl() = default;

	// 析构函数 - 确保 spdlog 资源被释放
	~MyLoggerImpl() {
		try {
			// 在程序退出前 flush 所有缓冲的日志
			if (file_logger) {
				file_logger->flush();
			}
#ifdef QT_CORE_LIB
			if (qt_logger) {
				qt_logger->flush();
			}
#endif
			// 关闭 spdlog，释放所有 logger 和全局资源
			spdlog::shutdown();
		}
		catch (const spdlog::spdlog_ex& ex) {
			// 在析构函数中捕获异常，避免程序崩溃
			std::cerr << "MyLogger Error (spdlog): Exception during shutdown: " << ex.what() << std::endl;
		}
		catch (const std::exception& ex) {
			std::cerr << "MyLogger Error: Exception during shutdown: " << ex.what() << std::endl;
		}
		catch (...) {
			std::cerr << "MyLogger Error: Unknown exception during shutdown." << std::endl;
		}
	}

	// 将自定义 LogLevel 转换为 spdlog level
	static spdlog::level::level_enum fromLogLevel(LogLevel level) {
		switch (level) {
		case LogLevel::Trace:    return spdlog::level::trace;
		case LogLevel::Debug:    return spdlog::level::debug;
		case LogLevel::Info:     return spdlog::level::info;
		case LogLevel::Warn:     return spdlog::level::warn;
		case LogLevel::Error:    return spdlog::level::err; // 注意是 err 不是 error
		case LogLevel::Critical: return spdlog::level::critical;
		case LogLevel::Off:      return spdlog::level::off;
		default:                 return spdlog::level::info; // 默认级别
		}
	}

	// 确保文件和控制台 logger 已初始化 (线程安全)
	void ensureFileLoggerInitialized() {
		std::lock_guard<std::recursive_mutex> lock(init_mutex); // 锁定初始化过程
		if (!file_logger) { // 只有当 logger 未初始化时才执行
			try {
				std::string logDir = createLogDirectory(); // 创建日志目录 (使用 WinAPI)
				if (logDir.empty()) {
					std::cerr << "MyLogger Error: Could not create or access log directory. File logging disabled." << std::endl;
					return; // 初始化失败，文件日志不可用
				}

				// 获取当前日期用于文件名
				auto now = std::chrono::system_clock::now();
				std::time_t now_c = std::chrono::system_clock::to_time_t(now);
				std::tm now_tm;
				localtime_s(&now_tm, &now_c); // 使用 Windows 安全版本 localtime_s
				char dateStr[20];
				std::strftime(dateStr, sizeof(dateStr), "%Y-%m-%d", &now_tm);
				std::string baseFileName = "log_" + std::string(dateStr); // 基础文件名 (不含扩展名)
				std::string fileName = logDir + "\\" + baseFileName + ".txt"; // 完整日志文件名

				// 1. 创建 rotating_file_sink (线程安全版本 _mt)
				// 参数：文件名, 单个文件最大大小 (10MB), 最大文件数
				auto file_sink = std::make_shared<spdlog::sinks::rotating_file_sink_mt>(fileName, 1048576 * 10, MAXFILES, false); // rotate_on_open=false
				file_sink->set_level(spdlog::level::trace); // 文件记录所有级别的日志
				// 设置文件日志格式: 时间戳 [级别] [源文件:行号 函数名] 消息
				file_sink->set_pattern("[%Y-%m-%d %H:%M:%S.%e] [%^%l%$] [%s:%# %!] %v");

				// 2. 创建 console_sink (带颜色, 线程安全版本 _mt)
				auto console_sink = std::make_shared<spdlog::sinks::stdout_color_sink_mt>();
				console_sink->set_level(spdlog::level::trace); // 控制台也输出所有级别
				// 设置控制台日志格式 (可以与文件不同，例如更简洁)
				console_sink->set_pattern("[%Y-%m-%d %H:%M:%S.%e] [%^%l%$] [%s:%# %!] %v"); // 与文件格式一致

				// 3. 组合 sinks
				std::vector<spdlog::sink_ptr> sinks{ console_sink, file_sink };

				// 4. 创建 logger
				// 参数：logger 名称, sinks 迭代器范围
				file_logger = std::make_shared<spdlog::logger>("file_console_logger", sinks.begin(), sinks.end());
				file_logger->set_level(spdlog::level::trace); // 设置 logger 的全局级别

				// 5. 设置 flush 策略 (例如，警告及以上级别立即 flush)
				file_logger->flush_on(spdlog::level::warn);

				// 6. 注册 logger (使其可以通过 spdlog::get() 获取，并参与 spdlog::shutdown())
				spdlog::register_logger(file_logger);

				// 7. 设置全局定期 flush (可选)
				spdlog::flush_every(std::chrono::seconds(5));

				// 打印一条初始化成功的日志（可选）
				file_logger->info("File and Console logger initialized successfully.");

			}
			catch (const spdlog::spdlog_ex& ex) {
				std::cerr << "MyLogger Error (spdlog): Failed to initialize file logger: " << ex.what() << std::endl;
				file_logger.reset(); // 初始化失败，重置指针
			}
			catch (const std::exception& ex) {
				std::cerr << "MyLogger Error: Failed to initialize file logger: " << ex.what() << std::endl;
				file_logger.reset();
			}
			catch (...) {
				std::cerr << "MyLogger Error: Unknown error during file logger initialization." << std::endl;
				file_logger.reset();
			}
		}
	}

#ifdef QT_CORE_LIB
	// 确保 Qt logger 已初始化 (线程安全)
	void ensureQtLoggerInitialized() {
		std::lock_guard<std::recursive_mutex> lock(init_mutex); // 锁定初始化过程
		// 只有当 Qt logger 未初始化且已绑定控件时才执行
		if (!qt_logger && (bound_browser || bound_edit)) {
			try {
				// 1. 创建 Qt Sink (线程安全版本 _mt)
				// 根据绑定的控件类型选择合适的 append 方法
				if (bound_browser) {
					// 使用 "append" 方法将格式化文本（可能包含 HTML）添加到 QTextBrowser
					// *** 移除第三个参数 &qt_mutex ***
					qt_sink = std::make_shared<spdlog::sinks::qt_sink_mt>(bound_browser, "append");
				}
				else if (bound_edit) {
					// 使用 "appendPlainText" 方法将纯文本添加到 QTextEdit
					// *** 移除第三个参数 &qt_mutex ***
					qt_sink = std::make_shared<spdlog::sinks::qt_sink_mt>(bound_edit, "appendPlainText");
				}
				else {
					return; // 不应到达这里
				}

				qt_sink->set_level(spdlog::level::trace);
				qt_sink->set_pattern("[%Y-%m-%d %H:%M:%S] [%^%l%$] %v");

				std::vector<spdlog::sink_ptr> sinks{ qt_sink };
				qt_logger = std::make_shared<spdlog::logger>("qt_logger", sinks.begin(), sinks.end());
				qt_logger->set_level(spdlog::level::trace);
				spdlog::register_logger(qt_logger);
				qt_logger->info("Qt logger initialized successfully.");

			}
			catch (const spdlog::spdlog_ex& ex) {
				std::cerr << "MyLogger Error (spdlog): Failed to initialize Qt logger: " << ex.what() << std::endl;
				qt_logger.reset();
				qt_sink.reset();
			}
			catch (const std::exception& ex) {
				std::cerr << "MyLogger Error: Failed to initialize Qt logger: " << ex.what() << std::endl;
				qt_logger.reset();
				qt_sink.reset();
			}
			catch (...) {
				std::cerr << "MyLogger Error: Unknown error during Qt logger initialization." << std::endl;
				qt_logger.reset();
				qt_sink.reset();
			}
		}
	}

	// 绑定 QTextBrowser (内部实现, 线程安全)
	void bindQtWidgetInternal(QTextBrowser* textBrowser) {
		std::lock_guard<std::recursive_mutex> lock(init_mutex); // 锁定，防止并发修改绑定
		if (bound_browser == textBrowser && textBrowser != nullptr) return; // 已经是同一个，无需操作

		// 如果之前绑定了 logger，需要先注销并重置
		if (qt_logger) {
			try {
				spdlog::drop("qt_logger"); // 从 spdlog 注销
			}
			catch (const spdlog::spdlog_ex& ex) {
				std::cerr << "MyLogger Warning (spdlog): Failed to drop previous qt_logger: " << ex.what() << std::endl;
			}
			qt_logger.reset();
			qt_sink.reset();
		}

		// 更新绑定关系
		bound_browser = textBrowser;
		bound_edit = nullptr; // 清除另一个绑定

		// 如果绑定了新的非空控件，则尝试初始化 Qt logger
		if (bound_browser) {
			ensureQtLoggerInitialized();
		}
	}

	// 绑定 QTextEdit (内部实现, 线程安全)
	void bindQtWidgetInternal(QTextEdit* textEdit) {
		std::lock_guard<std::recursive_mutex> lock(init_mutex); // 锁定
		if (bound_edit == textEdit && textEdit != nullptr) return; // 已经是同一个

		// 注销并重置旧 logger
		if (qt_logger) {
			try {
				spdlog::drop("qt_logger");
			}
			catch (const spdlog::spdlog_ex& ex) {
				std::cerr << "MyLogger Warning (spdlog): Failed to drop previous qt_logger: " << ex.what() << std::endl;
			}
			qt_logger.reset();
			qt_sink.reset();
		}

		// 更新绑定关系
		bound_edit = textEdit;
		bound_browser = nullptr;

		// 尝试初始化新 logger
		if (bound_edit) {
			ensureQtLoggerInitialized();
		}
	}
#endif // QT_CORE_LIB

	// 创建日志目录 (使用 Windows API, C++14 兼容)
	std::string createLogDirectory() {
		char buffer[MAX_PATH];
		// 获取当前进程可执行文件的完整路径
		if (GetModuleFileNameA(nullptr, buffer, MAX_PATH) == 0) {
			DWORD error = GetLastError();
			std::cerr << "MyLogger Error: GetModuleFileNameA failed. Error code: " << error << std::endl;
			return ""; // 返回空字符串表示失败
		}

		std::string exePath = std::string(buffer);
		// 查找最后一个路径分隔符
		size_t lastSlash = exePath.find_last_of("\\/");
		if (lastSlash == std::string::npos) {
			std::cerr << "MyLogger Error: Could not determine executable directory from path: " << exePath << std::endl;
			return ""; // 无法解析路径
		}
		// 构建日志目录路径 (在可执行文件同级目录下创建 "logs" 子目录)
		std::string logDir = exePath.substr(0, lastSlash) + "\\logs";

		// 在创建目录之前，先管理（清理）旧的日志文件
		// manageLogFiles 函数本身会处理目录不存在的情况
		if (!manageLogFiles(logDir)) {
			// manageLogFiles 内部会打印警告信息
			std::cerr << "MyLogger Warning: Log file management encountered issues for directory: '" << logDir << "'" << std::endl;
			// 即使管理失败，仍然尝试创建目录
		}

		// 尝试创建日志目录
		// CreateDirectoryA:
		// - 返回 TRUE: 成功创建
		// - 返回 FALSE:
		//   - GetLastError() == ERROR_ALREADY_EXISTS: 目录已存在 (也视为成功)
		//   //   - GetLastError() != ERROR_ALREADY_EXISTS: 创建失败
		if (CreateDirectoryA(logDir.c_str(), nullptr)) {
			// 目录创建成功
			return logDir;
		}
		else {
			DWORD error = GetLastError();
			if (error == ERROR_ALREADY_EXISTS) {
				// 目录已存在，是预期情况，返回目录路径
				return logDir;
			}
			else {
				// 其他创建目录错误
				std::cerr << "MyLogger Error: Failed to create log directory '" << logDir << "'. CreateDirectoryA failed. Error code: " << error << std::endl;
				return ""; // 返回空字符串表示失败
			}
		}
	}

	// 管理日志文件 (删除旧文件，保留 MAXFILES 个) (使用 Windows API)
	bool manageLogFiles(const std::string& logDir) {
		// 将 UTF-8 编码的 std::string 转换为宽字符 (UTF-16) 以供 Windows API 使用
		int size_needed = MultiByteToWideChar(CP_UTF8, 0, logDir.c_str(), static_cast<int>(logDir.size()), nullptr, 0);
		if (size_needed <= 0) {
			// 如果目录不存在，转换大小可能为 0 或负数，这不一定是错误
			// GetLastError() 可能返回 ERROR_INVALID_PARAMETER 或其他
			// 认为这种情况是正常的，允许后续创建目录
			return true;
		}
		std::wstring wLogDir;
		wLogDir.resize(size_needed);
		if (MultiByteToWideChar(CP_UTF8, 0, logDir.c_str(), static_cast<int>(logDir.size()), &wLogDir[0], size_needed) == 0) {
			std::cerr << "MyLogger Error: MultiByteToWideChar failed to convert log directory path to wide string. Error code: " << GetLastError() << std::endl;
			return false; // 转换失败，无法继续
		}

		// 构建搜索模式，例如 "C:\path\to\logs\log_*.txt"
		std::wstring searchPattern = wLogDir + L"\\log_*.txt";
		WIN32_FIND_DATAW findFileData; // 用于存储文件信息 (宽字符版)
		HANDLE hFind = FindFirstFileW(searchPattern.c_str(), &findFileData); // 查找第一个匹配文件

		// 存储找到的日志文件及其最后写入时间
		std::vector<std::pair<std::wstring, FILETIME>> files;

		// 检查 FindFirstFileW 的结果
		if (hFind == INVALID_HANDLE_VALUE) {
			DWORD error = GetLastError();
			// 如果错误是找不到文件或路径，说明没有旧日志文件，这是正常情况
			if (error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND) {
				return true; // 没有文件需要管理，操作成功
			}
			// 其他错误，打印警告但允许程序继续
			std::wcerr << L"MyLogger Warning: Could not access log directory for cleanup: '" << wLogDir << L"'. FindFirstFileW failed. Error code: " << error << std::endl;
			return true; // 认为管理操作“成功”，因为没有阻止程序运行
		}

		bool errorDuringOperation = false; // 标记在枚举或删除过程中是否发生错误
		// 循环查找所有匹配的文件
		do {
			// 忽略目录，只处理文件
			if (!(findFileData.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
				std::wstring fileName = findFileData.cFileName;
				// 做一个基本的文件名格式检查，避免误删其他文件
				if (fileName.rfind(L"log_", 0) == 0 && fileName.length() > 14 /* log_YYYY-MM-DD.txt 长度至少是 15 */ && fileName.substr(fileName.length() - 4) == L".txt") {
					// 将文件名和最后写入时间存储起来
					files.emplace_back(fileName, findFileData.ftLastWriteTime);
				}
			}
		} while (FindNextFileW(hFind, &findFileData) != 0); // 继续查找下一个文件

		// 检查 FindNextFileW 循环结束后的错误状态
		DWORD dwError = GetLastError();
		FindClose(hFind); // 关闭查找句柄

		// 如果最后一个错误不是 ERROR_NO_MORE_FILES，说明查找过程中可能出错
		if (dwError != ERROR_NO_MORE_FILES) {
			std::wcerr << L"MyLogger Warning: Error occurred while enumerating log files in '" << wLogDir << L"'. FindNextFileW failed. Error code: " << dwError << std::endl;
			errorDuringOperation = true; // 标记有错误发生
		}

		// 如果找到的文件数量超过了最大限制
		if (files.size() > static_cast<size_t>(MAXFILES)) {
			// 按文件的最后写入时间排序 (旧文件在前)
			std::sort(files.begin(), files.end(), [](const auto& a, const auto& b) {
				// CompareFileTime 返回值: <0 (a<b), 0 (a=b), >0 (a>b)
				return CompareFileTime(&a.second, &b.second) < 0;
				});

			// 计算需要删除的文件数量
			int filesToDelete = static_cast<int>(files.size()) - MAXFILES;
			// 删除最旧的文件
			for (int i = 0; i < filesToDelete; ++i) {
				std::wstring fullPath = wLogDir + L"\\" + files[i].first; // 构建完整文件路径
				if (!DeleteFileW(fullPath.c_str())) { // 尝试删除文件
					DWORD deleteError = GetLastError();
					// 如果错误不是“文件未找到”（可能已被其他进程删除），则记录警告
					if (deleteError != ERROR_FILE_NOT_FOUND) {
						std::wcerr << L"MyLogger Warning: Failed to delete old log file: '" << fullPath << L"'. Error code: " << deleteError << std::endl;
						errorDuringOperation = true; // 标记有错误发生
					}
				}
				// else {
				//     // 可选：打印已删除文件的信息
				//     std::wcout << L"MyLogger Info: Deleted old log file: " << fullPath << std::endl;
				// }
			}
		}

		// 如果整个过程中没有严重错误，返回 true
		return !errorDuringOperation;
	}


	// --- 核心日志记录方法 (接收格式化好的字符串) ---

	// 记录到文件/控制台
	void log(LogLevel level, const char* file, int line, const char* function, const std::string& message) {
		ensureFileLoggerInitialized(); // 确保 logger 已初始化
		if (file_logger) {
			try {
				// 创建 spdlog 源位置信息
				spdlog::source_loc loc{ file, line, function };
				// 使用 spdlog logger 的 log 方法记录日志
				// 参数：源位置, 日志级别, 消息 (使用 string_view 避免不必要的拷贝)
				file_logger->log(loc, fromLogLevel(level), spdlog::string_view_t(message.data(), message.size()));
			}
			catch (const spdlog::spdlog_ex& ex) {
				std::cerr << "MyLogger Error (spdlog) during file/console log: " << ex.what() << std::endl;
			}
			catch (const std::exception& ex) {
				std::cerr << "MyLogger Error during file/console log: " << ex.what() << std::endl;
			}
			catch (...) {
				std::cerr << "MyLogger Error: Unknown exception during file/console log." << std::endl;
			}
		}
		// else {
			// 如果 logger 初始化失败，可以在这里输出到 cerr 作为备用
			// std::cerr << "MyLogger Fallback: File logger not available. [" << function << "] " << message << std::endl;
		// }
	}

#ifdef QT_CORE_LIB
	// 记录到 Qt 控件
	void qt_log(LogLevel level, const char* file, int line, const char* function, const std::string& message) {
		ensureQtLoggerInitialized(); // 确保 Qt logger 已初始化 (如果控件已绑定)
		if (qt_logger) {
			// QMutexLocker locker(&qt_mutex); // <--- 移除这一行，qt_sink_mt 内部是线程安全的
			try {
				spdlog::source_loc loc{ file, line, function };
				qt_logger->log(loc, fromLogLevel(level), spdlog::string_view_t(message.data(), message.size()));
			}
			catch (const spdlog::spdlog_ex& ex) {
				std::cerr << "MyLogger Error (spdlog) during Qt log: " << ex.what() << std::endl;
			}
			catch (const std::exception& ex) {
				std::cerr << "MyLogger Error during Qt log: " << ex.what() << std::endl;
			}
			catch (...) {
				std::cerr << "MyLogger Error: Unknown exception during Qt log." << std::endl;
			}
		}
	}

	// 同时记录到文件/控制台和 Qt 控件
	void both_log(LogLevel level, const char* file, int line, const char* function, const std::string& message) {
		// 先记录到文件/控制台 (内部会检查初始化)
		log(level, file, line, function, message);
		// 再记录到 Qt (内部会检查初始化)
		qt_log(level, file, line, function, message);
	}
#endif // QT_CORE_LIB
};


// --- MyLogger Class Implementation (公共接口) ---

// 获取单例实例 (线程安全 Meyers' Singleton)
MyLogger& MyLogger::getInstance() {
	static MyLogger instance; // C++11 保证静态局部变量初始化是线程安全的
	return instance;
}

// 构造函数 - 初始化 Pimpl 和日志开关
MyLogger::MyLogger() : pimpl(std::make_unique<MyLoggerImpl>()), loggingEnabled(false) { // 默认禁用日志
	// 构造函数中不进行 logger 初始化，推迟到第一次使用时
}

// 析构函数 - 默认即可，unique_ptr 会自动管理 pimpl 的销毁
MyLogger::~MyLogger() = default;

// 设置日志启用/禁用状态
void MyLogger::setLoggingEnabled(bool enabled) {
	loggingEnabled = enabled;
	// 注意：这里不主动初始化/关闭 logger。
	// 初始化在第一次调用日志宏时按需进行 (lazy initialization)。
	// 关闭通过 MyLoggerImpl 的析构函数中的 spdlog::shutdown() 实现。
	// 如果需要禁用时立即释放资源，可以在这里添加 pimpl->shutdown() 逻辑，但不推荐，
	// 因为可能再次启用，频繁初始化/关闭开销大。
}

// 检查日志是否启用
bool MyLogger::isLoggingEnabled() const {
	return loggingEnabled;
}

#ifdef QT_CORE_LIB
// 绑定 QTextBrowser 控件
void MyLogger::bindQtWidget(QTextBrowser* textBrowser) {
	if (pimpl) {
		pimpl->bindQtWidgetInternal(textBrowser);
	}
}

// 绑定 QTextEdit 控件
void MyLogger::bindQtWidget(QTextEdit* textEdit) {
	if (pimpl) {
		pimpl->bindQtWidgetInternal(textEdit);
	}
}
#endif // QT_CORE_LIB

// --- 公共日志接口实现 (调用 pimpl) ---

// 通用日志方法 (供特定级别方法调用)
void MyLogger::log(LogLevel level, const char* file, int line, const char* function, const std::string& message) {
	// 只有启用日志且 pimpl 有效时才记录
	if (!loggingEnabled || !pimpl) return;
	pimpl->log(level, file, line, function, message);
}

// 特定级别的日志方法 (供宏调用)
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
// 通用 Qt 日志方法
void MyLogger::qt_log(LogLevel level, const char* file, int line, const char* function, const std::string& message) {
	if (!loggingEnabled || !pimpl) return;
	pimpl->qt_log(level, file, line, function, message);
}

// 特定级别的 Qt 日志方法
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

// 通用 Both 日志方法
void MyLogger::both_log(LogLevel level, const char* file, int line, const char* function, const std::string& message) {
	if (!loggingEnabled || !pimpl) return;
	pimpl->both_log(level, file, line, function, message);
}

// 特定级别的 Both 日志方法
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
#endif // QT_CORE_LIB