# MyLogger C++ Logging Library

[![Language](https://img.shields.io/badge/language-C%2B%2B-blue.svg)](https://isocpp.org/)
[![Platform](https://img.shields.io/badge/platform-Windows-lightgrey.svg)](https://www.microsoft.com/windows/)
[![Dependency](https://img.shields.io/badge/dependency-spdlog-brightgreen.svg)](https://github.com/gabime/spdlog)
[![Qt Support](https://img.shields.io/badge/Qt%20Support-Optional-orange.svg)](https://www.qt.io/)
<!-- Optional: Add license badge -->
<!-- [![License: MIT](https://img.shields.io/badge/License-MIT-yellow.svg)](https://opensource.org/licenses/MIT) -->

一个灵活且高性能的 C++ 日志库，专为 Windows 应用程序设计。它基于著名的 [spdlog](https://github.com/gabime/spdlog) 库构建，提供文件和控制台日志记录，并可选支持将日志直接输出到 Qt 控件。通过稳定的 C 风格 API 导出，方便在 DLL 环境中使用。

## 功能特性

*   **多目标日志**: 同时记录到控制台（带颜色高亮）和按日期/大小轮转的日志文件。
*   **基于 spdlog**: 继承了 spdlog 的高性能和丰富特性。
*   **可选 Qt 集成**: 可以将日志实时显示在 `QTextBrowser` 或 `QTextEdit` 控件上（需要启用 Qt 支持编译）。
*   **日志级别**: 支持 Trace, Debug, Info, Warn, Error, Critical 等标准日志级别。
*   **源代码位置**: 自动记录日志发生的文件、行号和函数名。
*   **格式化**: 使用 [fmtlib](https://fmt.dev/) 风格的格式化字符串 (与 `spdlog` 一致)。
*   **文件轮转与清理**:
    *   日志文件按日期命名 (`log_YYYY-MM-DD.txt`)。
    *   单个文件达到设定大小 (默认 10MB) 时自动轮转。
    *   可配置保留的最大日志文件数量 (默认 10)，启动时自动清理旧文件。
*   **线程安全**: 设计用于多线程环境。
*   **C 风格 API**: 提供稳定的 C 接口，易于跨 DLL 边界调用。
*   **配置简单**: 可通过 API 函数启用/禁用日志、设置最大文件数、绑定 Qt 控件。

## 系统要求与依赖

*   **操作系统**: Windows
*   **编译器**: 支持 C++11 或更高标准的 C++ 编译器 (已在 Visual Studio 测试)
*   **核心依赖**:
    *   [spdlog](https://github.com/gabime/spdlog) (需要集成到本库的构建过程中或单独提供)
    *   Windows SDK (`Windows.h`, `PathCch.lib`)
*   **可选依赖 (用于 Qt 支持)**:
    *   Qt 5 或 Qt 6 (Core, GUI 模块)

## 如何构建 (针对库开发者)

1.  **获取依赖**: 确保 spdlog 库的头文件和源代码（如果需要编译）可用。如果启用 Qt 支持，确保 Qt 开发环境已配置。
2.  **配置项目**: 在 Visual Studio 项目中，根据需要定义 `QT_CORE_LIB` 宏 (例如，在项目属性 -> C/C++ -> 预处理器 -> 预处理器定义中添加 `QT_CORE_LIB`) 来启用 Qt 相关功能。
3.  **构建**: 生成 (Build) `MyLogger` DLL 项目。
4.  **输出**: 将在输出目录找到 `MyLogger.dll` 和对应的导入库 `MyLogger.lib`。

## 如何在你的项目中使用

**1. 包含头文件:**

   将**公共 API 头文件**（例如 `MyLoggerAPI.h`，**注意：此文件未在提供代码中给出，需要你根据需要创建或确认其存在**）复制到你的项目包含目录中。此头文件应包含 C API 函数声明和日志宏定义。

   ```cpp
   // 假设公共头文件是 MyLoggerAPI.h
   #include "MyLoggerAPI.h"
   ```





**2. 配置项目链接:**

   在你的 Visual Studio 项目设置中：

   *   **附加包含目录 (Additional Include Directories)**:
      (`项目属性 -> C/C++ -> 常规`) 添加 `MyLoggerAPI.h` 所在的目录。
   *   **附加库目录 (Additional Library Directories)**:
      (`项目属性 -> 链接器 -> 常规`) 添加 `MyLogger.lib` 文件所在的目录。
   *   **附加依赖项 (Additional Dependencies)**:
      (`项目属性 -> 链接器 -> 输入`) 添加 `MyLogger.lib`。
   *   **运行时依赖**: 确保 `MyLogger.dll` 文件在使用时可以被你的应用程序找到（例如，放在同一目录下或系统路径中）。

**3. 初始化和使用:**

   在使用任何日志功能之前，需要先启用日志记录。

   **基本用法:**

   ```cpp
   #include "MyLoggerAPI.h" // 假设的公共头文件
   #include <iostream>
   #include <string>

   int main() {
       // 1. 启用日志记录 (必须在使用前调用)
       MyLogger_SetEnabled(true);

       // 2. (可选) 配置最大文件数
       MyLogger_SetMaxFiles(5); // 保留最多 5 个日志文件

       std::cout << "MyLogger is enabled. Application starting..." << std::endl;

       // 3. 使用日志宏进行记录 (假设宏定义在 MyLoggerAPI.h 中)
       std::string userName = "Alice";
       int userID = 123;

       LOG_INFO("User '{}' (ID: {}) logged in.", userName, userID); // 使用 fmtlib 风格格式化
       LOG_WARN("Configuration file not found, using defaults.");
       LOG_ERROR("Failed to process request {}. Error code: {}", "REQ-456", 500);

       try {
           // 模拟可能抛出异常的操作
           throw std::runtime_error("Something critical happened!");
       } catch (const std::exception& e) {
           LOG_CRITICAL("Unhandled exception caught in main: {}", e.what());
           // 注意：Critical 日志记录后，程序可能继续运行或根据需要退出
       }

       // 4. (可选) 在程序退出前禁用日志 (非必须，析构函数会处理)
       // MyLogger_SetEnabled(false);

       return 0;
   }
   ```

   **Qt 集成用法 (需要定义 `QT_CORE_LIB` 编译库和你的应用):**

   ```cpp
   #include "MyLoggerAPI.h"
   #include <QApplication>
   #include <QTextBrowser>
   #include <QPushButton>
   #include <QVBoxLayout>
   #include <QWidget>

   int main(int argc, char *argv[]) {
       QApplication app(argc, argv);

       QWidget window;
       QVBoxLayout *layout = new QVBoxLayout(&window);
       QTextBrowser *logBrowser = new QTextBrowser();
       QPushButton *testButton = new QPushButton("Log Both");
       layout->addWidget(logBrowser);
       layout->addWidget(testButton);

       // 1. 启用日志
       MyLogger_SetEnabled(true);

       // 2. 绑定 QTextBrowser
       MyLogger_BindBrowser(logBrowser); // 日志将开始出现在这里

       LOG_INFO("Application started with Qt support."); // 会显示在控制台、文件和 QTextBrowser

       QObject::connect(testButton, &QPushButton::clicked, [](){
           static int count = 0;
           // 使用 LOG_BOTH 宏同时记录到所有目标 (文件/控制台 + Qt)
           LOG_BOTH_INFO("Button clicked {} times.", ++count);
           // 使用 LOG_QT 宏仅记录到 Qt 控件
           LOG_QT_WARN("This message only appears in the Qt widget.");
       });

       window.show();
       return app.exec();
   }
   ```

## API 参考 (C 风格接口)

这些函数是 DLL 导出的公共接口，应在你的应用程序中调用。

*   `void MyLogger_SetEnabled(bool enabled)`: 全局启用或禁用所有日志记录。必须先启用才能记录任何日志。
*   `bool MyLogger_IsEnabled()`: 检查日志记录当前是否已启用。
*   `void MyLogger_SetMaxFiles(int count)`: 设置日志文件轮转时保留的最大文件数量（例如，设为 5 表示保留 `log_YYYY-MM-DD.txt` 到 `log_YYYY-MM-DD.4.txt`）。`count` 应大于 0。
*   `void MyLogger_BindBrowser(QTextBrowser* textBrowser)`: **(Qt)** 将日志输出绑定到一个 `QTextBrowser` 控件。后续通过 `LOG_QT_...` 或 `LOG_BOTH_...` 宏记录的日志会显示在此控件上。传递 `nullptr` 解除绑定。
*   `void MyLogger_BindEdit(QTextEdit* textEdit)`: **(Qt)** 将日志输出绑定到一个 `QTextEdit` 控件。行为类似 `MyLogger_BindBrowser`。传递 `nullptr` 解除绑定。

## 日志宏 (预期在 `MyLoggerAPI.h` 中定义)

推荐使用以下宏进行日志记录，它们会自动包含源代码位置信息并处理格式化。

*   `LOG_INFO(fmt, ...)`: 记录信息级别日志到文件和控制台。
*   `LOG_WARN(fmt, ...)`: 记录警告级别日志到文件和控制台。
*   `LOG_ERROR(fmt, ...)`: 记录错误级别日志到文件和控制台。
*   `LOG_CRITICAL(fmt, ...)`: 记录严重错误级别日志到文件和控制台。
*   `(可能还有 LOG_TRACE 和 LOG_DEBUG)`

*如果启用了 Qt 支持:*

*   `LOG_QT_INFO(fmt, ...)`: **仅**记录信息级别日志到绑定的 Qt 控件。
*   `LOG_QT_WARN(fmt, ...)`: **仅**记录警告级别日志到绑定的 Qt 控件。
*   `LOG_QT_ERROR(fmt, ...)`: **仅**记录错误级别日志到绑定的 Qt 控件。
*   `LOG_QT_CRITICAL(fmt, ...)`: **仅**记录严重错误级别日志到绑定的 Qt 控件。
*   `LOG_BOTH_INFO(fmt, ...)`: **同时**记录信息级别日志到文件/控制台**和**绑定的 Qt 控件。
*   `LOG_BOTH_WARN(fmt, ...)`: **同时**记录警告级别日志到文件/控制台**和**绑定的 Qt 控件。
*   `LOG_BOTH_ERROR(fmt, ...)`: **同时**记录错误级别日志到文件/控制台**和**绑定的 Qt 控件。
*   `LOG_BOTH_CRITICAL(fmt, ...)`: **同时**记录严重错误级别日志到文件/控制台**和**绑定的 Qt 控件。

*格式化 (`fmt, ...`) 遵循 [fmtlib](https://fmt.dev/latest/syntax.html) 语法，例如 `LOG_INFO("Value: {}", 42);`*

## 注意事项

*   **日志目录**: 日志文件默认保存在可执行文件所在目录下的 `logs` 子目录中。确保应用程序有权在该位置创建目录和写入文件。
*   **初始化**: 务必在程序早期调用 `MyLogger_SetEnabled(true)` 来启用日志记录。
*   **性能**: 虽然 spdlog 非常快，但过度频繁的日志记录（尤其是在循环内部或性能敏感的代码路径中进行文件 I/O）仍然可能影响性能。
*   **Qt 线程**: Qt sink (`qt_sink_mt`) 是线程安全的，可以在非 GUI 线程中调用日志宏，日志消息会被安全地投递到 GUI 线程进行显示。

## 许可证


本项目采用 [Apache-2.0] 许可证授权 - 详情请参阅 `LICENSE.md` 文件。



---
