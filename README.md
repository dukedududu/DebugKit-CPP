# DebugKit (原 DebugTool)

[English](#english) | [中文](#chinese)

---

<a name="chinese"></a>
# DebugKit - 高性能 C++ 异步日志库 (Header-Only)

DebugKit 是一个轻量级、高性能、跨平台的 C++17 异步日志库。它采用 Header-Only 设计，只需引入一个头文件即可使用，旨在解决传统同步日志在高并发场景下的性能瓶颈。

**v3.1.0 重大更新**: 引入了**路径模板 (Path Pattern)** 和 **输出槽 (Sink) 策略模式**，支持极其灵活的日志文件分类管理。

## 🚀 核心特性

*   **⚡ 异步日志**: 独立的后台线程处理文件 I/O，主业务线程零阻塞，极大提升程序吞吐量。
*   **🔒 线程安全**: 完整的线程安全设计，支持多线程并发调用 `log` 函数，自动记录 **Thread ID**。
*   **🎨 路径模板 & 彩色输出**: 支持 `%Y`, `%L` 等占位符分类日志；控制台输出根据等级自动着色 (Info=绿, Warn=黄, Error=红)。
*   **📦 STL 容器支持**: 直接通过 `LOG_INFO("%", vec)` 打印 `std::vector`, `std::map` 等容器内容。
*   **📂 双重轮转**: 自动按**日期**和**文件大小**分割日志文件，防止单文件过大。
*   **🔌 可插拔架构**: 基于 Sink 的策略模式，易于扩展新的输出目标（如控制台、网络、数据库）。
*   **📦 Header-Only**: 无需编译链接库，单文件直接集成。
*   **💻 跨平台**: 完美支持 Windows (MSVC/MinGW) 和 Linux (GCC/Clang)。
*   **🧰 通用调试工具**: 内置 Hex Dump (十六进制查看)、Scoped Timer (耗时统计) 和 ASSERT (断言)。

## 📊 性能基准测试

在普通开发机 (Windows/MinGW, 4 线程并发写入 200,000 条日志) 上的实测数据：

| 指标 | 数值 | 说明 |
| :--- | :--- | :--- |
| **调用耗时** | **~0.76 微秒/条** | 主业务线程几乎零阻塞 (153ms 完成 20万次调用) |
| **吞吐量 (调用)** | **~130 万条/秒** | 极高的并发写入能力 |
| **磁盘写入** | **~10 万条/秒** | 后台线程持续高效写入 (受限于磁盘物理速度) |

> **结论**: 异步架构使得业务线程的日志记录速度是磁盘实际写入速度的 **13 倍**以上。

## 📂 项目文件与编译说明

### 核心文件

| 文件名 | 类型 | 说明 |
| :--- | :--- | :--- |
| `debug_tool.h` | **Core** | 核心头文件 (Header-Only)，包含所有功能实现。项目中只需引入此文件。 |
| `demo_v3_1.cpp` | **Demo** | 功能演示代码。展示了基本日志、路径模板、十六进制查看、Timer 和 CrashHandler 的用法。 |
| `benchmark.cpp` | **Test** | 性能基准测试代码。用于测试多线程高并发下的写入吞吐量。 |

### 🔨 编译指南

DebugKit 仅依赖 C++17 标准库，无第三方依赖。

#### Windows (MinGW / GCC)
```bash
# 编译 Demo
g++ -o demo.exe demo_v3_1.cpp -std=c++17 -O2

# 编译 Benchmark
g++ -o benchmark.exe benchmark.cpp -std=c++17 -O2
```

#### Windows (MSVC / Visual Studio)
```cmd
:: 编译 Demo
cl /EHsc /std:c++17 /O2 demo_v3_1.cpp

:: 编译 Benchmark
cl /EHsc /std:c++17 /O2 benchmark.cpp
```

#### Linux (GCC / Clang)
```bash
# 编译 Demo (需链接 pthread)
g++ -o demo demo_v3_1.cpp -std=c++17 -pthread -O2

# 编译 Benchmark
g++ -o benchmark benchmark.cpp -std=c++17 -pthread -O2
```

## 🛠️ 快速开始

### 1. 引入头文件

将 `debug_tool.h` 复制到您的项目中。

```cpp
#include "debug_tool.h"
```

### 2. 初始化配置

```cpp
int main() {
    // 启用日志
    DebugTool::setEnabled(true);
    DebugTool::setLogLevel(DebugTool::LogLevel::INFO);

    // [核心功能] 配置日志存储路径模板
    // 示例 1: 按等级分类存储 (ERROR 在单独文件夹)
    // 效果: ./logs/INFO/2026-03-02.log, ./logs/ERROR/2026-03-02.log
    DebugTool::configure("./logs/%L/%Y-%m-%d.log", true);
    
    // ... 您的代码
    
    DebugTool::shutdown(); // 程序退出前关闭
    return 0;
}
```

### 3. 记录日志 (使用便捷宏)

推荐使用 v3.1.0 新增的便捷宏，无需手动填写文件和行号：

```cpp
int temperature = 25;
LOG_INFO("Current Temp: % C", temperature);

// 记录错误
LOG_ERROR("Connection failed: code %", 404);

// 记录警告
LOG_WARN("Disk space low: % GB left", 1.5);
```

### 4. 高级调试功能 (v3.1.0 新增)

DebugKit 不仅仅是日志库，更是您的全能调试助手：

#### 🔍 十六进制查看 (Hex Dump)
查看二进制数据（如网络包、文件头）的神器。

```cpp
char data[] = {0x01, 0x02, 0xFF, 0xAA};
LOG_HEX("Network Packet", data, sizeof(data));
// 输出:
// [INFO] Network Packet:
// 01 02 ff aa 
```

#### ⏱️ 性能耗时统计 (Scoped Timer)
基于 RAII 机制，自动统计作用域内的代码执行时间。

```cpp
{
    LOG_TIMER("ComplexCalculation"); // 离开作用域时自动输出耗时
    // ... 执行耗时操作 ...
    DebugKit::SleepMs(50);
}
// 输出: [INFO] [Timer] ComplexCalculation took 50.12 ms
```

#### 🛑 断言检查 (ASSERT)
条件不满足时记录 FATAL 错误并终止程序。

```cpp
int* ptr = nullptr;
DEBUG_ASSERT(ptr != nullptr, "Pointer cannot be null!");
```

#### 📦 STL 容器直接输出 (New in v3.1.0)
支持直接打印 `std::vector`, `std::map` 等标准容器，无需手动循环。

```cpp
std::vector<int> vec = {1, 2, 3};
LOG_INFO("Vector: %", vec); // 输出: Vector: [1, 2, 3]

std::map<std::string, int> map = {{"key", 1}};
LOG_INFO("Map: %", map);    // 输出: Map: {key: 1}
```

#### 💥 崩溃处理 (Crash Handler)
捕获段错误 (SIGSEGV) 等崩溃信号，尝试在程序退出前刷新日志。

```cpp
// 在 main 函数开头调用
DebugTool::installCrashHandler();
```

## 📊 API 速查表

| 功能 | 宏 / 函数 | 说明 |
| :--- | :--- | :--- |
| **普通日志** | `LOG_INFO(fmt, ...)` | 记录 INFO 级别日志 |
| | `LOG_WARN(fmt, ...)` | 记录 WARNING 级别日志 |
| | `LOG_ERROR(fmt, ...)` | 记录 ERROR 级别日志 |
| **二进制查看** | `LOG_HEX(desc, ptr, size)` | 以十六进制格式打印内存块 |
| **性能统计** | `LOG_TIMER(name)` | 统计当前作用域耗时 (RAII) |
| **断言检查** | `DEBUG_ASSERT(cond, msg)` | 如果 `cond` 为假，记录错误并终止程序 |
| **崩溃处理** | `DebugTool::installCrashHandler()` | 安装全局信号处理器 (Crash Handler) |
| **配置** | `DebugTool::configure(pattern)` | 设置日志路径模板 (支持 %Y, %L 等) |
| **开关** | `DebugTool::setEnabled(bool)` | 全局开启/关闭日志 |
| **关闭** | `DebugTool::shutdown()` | 刷新缓冲区并关闭后台线程 (退出前调用) |

## 🧩 路径模板详解

您可以在 `configure` 函数中使用以下占位符来定义日志文件的路径结构：

| 占位符 | 含义 | 示例值 |
| :--- | :--- | :--- |
| `%Y` | 年份 (Year) | `2026` |
| `%m` | 月份 (Month) | `03` |
| `%d` | 日期 (Day) | `02` |
| `%L` | 日志等级 (Level) | `INFO`, `WARNING`, `ERROR` |

**常见配置模式**:

1.  **按等级分文件夹**: `./logs/%L/%Y-%m-%d.log`
    *   `logs/INFO/2026-03-02.log`
    *   `logs/ERROR/2026-03-02.log`
2.  **按日期分文件夹**: `./logs/%Y-%m-%d/%L.log`
    *   `logs/2026-03-02/INFO.log`
    *   `logs/2026-03-02/ERROR.log`
3.  **扁平结构**: `./logs/app_%Y-%m-%d.log`
    *   `logs/app_2026-03-02.log`

## 🏗️ 架构设计与扩展

DebugKit v3.1.0 采用了灵活的 **策略模式 (Strategy Pattern)**：

*   **Logger (Context)**: 负责接收日志请求，格式化消息，并将消息分发给所有注册的 Sink。
*   **LogSink (Strategy Interface)**: 定义了日志输出的接口。
*   **RotatingFileSink (Concrete Strategy)**: 实现了基于文件轮转和路径模板的日志写入。

### 自定义 Sink 示例

您可以轻松扩展 DebugKit，将日志发送到控制台或其他目标：

```cpp
// 1. 定义您的 Sink
class ConsoleSink : public DebugTool::LogSink {
public:
    void log(const DebugTool::LogMessage& msg, const std::string& formattedMsg) override {
        // 直接输出到控制台
        std::cout << formattedMsg << std::endl;
    }
};

// 2. 注册 Sink (需修改 debug_tool.h 中的 Logger::init 或提供注册接口)
// 目前版本 RotatingFileSink 是默认内置的，未来版本将开放 addSink 接口。
```
*(注：当前版本主要通过 `configure` 配置默认的文件 Sink，高级用户可直接修改 `debug_tool.h` 添加新的 Sink)*

## 📝 版本历史

*   **v3.1.0 (2026-03-02)**: 
    *   新增路径模板 (Path Pattern) 支持。
    *   实现双重轮转 (日期 + 大小)。
    *   引入 LogSink 策略模式。
*   **v2.0.0**: 异步日志架构重构。
*   **v1.0.0**: 初始版本。

---

<a name="english"></a>
# DebugKit - High-Performance C++ Async Logging Library (Header-Only)

DebugKit is a lightweight, high-performance, cross-platform C++17 asynchronous logging library. Designed as a Header-Only library, it requires just one header file to integrate and is built to solve performance bottlenecks of traditional synchronous logging in high-concurrency scenarios.

**v3.1.0 Major Update**: Introduced **Path Pattern** and **Sink Strategy Pattern**, supporting highly flexible log file classification and management.

## 🚀 Key Features

*   **⚡ Async Logging**: Independent background thread handles file I/O, ensuring zero blocking for the main business thread and maximizing throughput.
*   **🔒 Thread Safe**: Fully thread-safe design, supports concurrent `log` calls from multiple threads, and automatically records **Thread ID**.
*   **🎨 Path Pattern & Color Output**: Supports log classification using placeholders like `%Y`, `%L`; Console output is automatically colored based on log level (Info=Green, Warn=Yellow, Error=Red).
*   **📦 STL Container Support**: Directly print contents of `std::vector`, `std::map`, etc., using `LOG_INFO("%", vec)`.
*   **📂 Double Rotation**: Automatically splits log files based on **Date** and **File Size** to prevent single files from becoming too large.
*   **🔌 Pluggable Architecture**: Based on the Sink Strategy Pattern, making it easy to extend new output targets (e.g., Console, Network, Database).
*   **📦 Header-Only**: No compilation or linking required; just include the single file.
*   **💻 Cross-Platform**: Perfect support for Windows (MSVC/MinGW) and Linux (GCC/Clang).
*   **🧰 Debug Utilities**: Built-in Hex Dump, Scoped Timer, and ASSERT macros.

## � Performance Benchmark

Benchmark results on a standard developer machine (Windows/MinGW, 4 threads concurrent writing 200,000 logs):

| Metric | Value | Description |
| :--- | :--- | :--- |
| **Call Latency** | **~0.76 µs/op** | Main thread is almost non-blocking (153ms for 200k calls) |
| **Throughput** | **~1.3M logs/sec** | Extremely high concurrent write capability |
| **Disk Write** | **~100k logs/sec** | Background thread writes efficiently (limited by disk IO) |

> **Conclusion**: The async architecture allows the business thread to log **13x** faster than the actual disk write speed.

## 📂 Project Files & Build Guide

### Files

| Filename | Type | Description |
| :--- | :--- | :--- |
| `debug_tool.h` | **Core** | The Header-Only library. Just include this in your project. |
| `demo_v3_1.cpp` | **Demo** | Feature showcase. Demonstrates logging, path patterns, HexDump, Timer, and CrashHandler. |
| `benchmark.cpp` | **Test** | Performance benchmark tool for testing concurrent write throughput. |

### 🔨 Compilation

DebugKit relies only on the C++17 standard library with no external dependencies.

#### Windows (MinGW / GCC)
```bash
g++ -o demo.exe demo_v3_1.cpp -std=c++17 -O2
g++ -o benchmark.exe benchmark.cpp -std=c++17 -O2
```

#### Windows (MSVC / Visual Studio)
```cmd
cl /EHsc /std:c++17 /O2 demo_v3_1.cpp
cl /EHsc /std:c++17 /O2 benchmark.cpp
```

#### Linux (GCC / Clang)
```bash
# Link with pthread
g++ -o demo demo_v3_1.cpp -std=c++17 -pthread -O2
g++ -o benchmark benchmark.cpp -std=c++17 -pthread -O2
```

## 🛠️ Quick Start

### 1. Include Header

Copy `debug_tool.h` to your project.

```cpp
#include "debug_tool.h"
```

### 2. Initialization

```cpp
int main() {
    // Enable logging
    DebugTool::setEnabled(true);
    DebugTool::setLogLevel(DebugTool::LogLevel::INFO);

    // [Core Feature] Configure log path pattern
    // Example 1: Classify by level (ERROR in separate folder)
    // Result: ./logs/INFO/2026-03-02.log, ./logs/ERROR/2026-03-02.log
    DebugTool::configure("./logs/%L/%Y-%m-%d.log", true);
    
    // ... Your code
    
    DebugTool::shutdown(); // Call before exit
    return 0;
}
```

### 3. Logging (Using Convenience Macros)

It is recommended to use the new convenience macros in v3.1.0, which automatically handle file and line number information:

```cpp
int temperature = 25;
LOG_INFO("Current Temp: % C", temperature);

// Log Error
LOG_ERROR("Connection failed: code %", 404);

// Log Warning
LOG_WARN("Disk space low: % GB left", 1.5);
```

### 4. Advanced Debug Features (New in v3.1.0)

DebugKit is more than just a logging library; it's your all-in-one debugging assistant:

#### 🔍 Hex Dump
A tool for viewing binary data (e.g., network packets, file headers).

```cpp
char data[] = {0x01, 0x02, 0xFF, 0xAA};
LOG_HEX("Network Packet", data, sizeof(data));
// Output:
// [INFO] Network Packet:
// 01 02 ff aa 
```

#### ⏱️ Scoped Timer
Based on RAII, automatically measures code execution time within a scope.

```cpp
{
    LOG_TIMER("ComplexCalculation"); // Output duration when leaving scope
    // ... heavy work ...
    DebugKit::SleepMs(50);
}
// Output: [INFO] [Timer] ComplexCalculation took 50.12 ms
```

#### 🛑 Assertion Check (ASSERT)
Records a FATAL error and terminates the program if the condition is not met.

```cpp
int* ptr = nullptr;
DEBUG_ASSERT(ptr != nullptr, "Pointer cannot be null!");
```

#### 📦 STL Container Support (New in v3.1.0)
Support for printing `std::vector`, `std::map`, etc., directly without manual loops.

```cpp
std::vector<int> vec = {1, 2, 3};
LOG_INFO("Vector: %", vec); // Output: Vector: [1, 2, 3]

std::map<std::string, int> map = {{"key", 1}};
LOG_INFO("Map: %", map);    // Output: Map: {key: 1}
```

#### 💥 Crash Handler
Captures crash signals (e.g., SIGSEGV) and attempts to flush logs before program exit.

```cpp
// Call at the beginning of main function
DebugTool::installCrashHandler();
```

## 📊 API Cheat Sheet

| Feature | Macro / Function | Description |
| :--- | :--- | :--- |
| **Normal Log** | `LOG_INFO(fmt, ...)` | Log INFO level message |
| | `LOG_WARN(fmt, ...)` | Log WARNING level message |
| | `LOG_ERROR(fmt, ...)` | Log ERROR level message |
| **Hex Dump** | `LOG_HEX(desc, ptr, size)` | Print memory block in hex format |
| **Timer** | `LOG_TIMER(name)` | Measure scope execution time (RAII) |
| **Assertion** | `DEBUG_ASSERT(cond, msg)` | Log error and terminate if `cond` is false |
| **Crash Handler** | `DebugTool::installCrashHandler()` | Install global signal handler |
| **Config** | `DebugTool::configure(pattern)` | Set log path pattern (supports %Y, %L, etc.) |
| **Switch** | `DebugTool::setEnabled(bool)` | Enable/Disable logging globally |
| **Shutdown** | `DebugTool::shutdown()` | Flush buffer and stop background thread |

## 🧩 Path Pattern Details

You can use the following placeholders in the `configure` function to define the log file path structure:

| Placeholder | Meaning | Example Value |
| :--- | :--- | :--- |
| `%Y` | Year | `2026` |
| `%m` | Month | `03` |
| `%d` | Day | `02` |
| `%L` | Log Level | `INFO`, `WARNING`, `ERROR` |

**Common Configuration Patterns**:

1.  **Group by Level**: `./logs/%L/%Y-%m-%d.log`
    *   `logs/INFO/2026-03-02.log`
    *   `logs/ERROR/2026-03-02.log`
2.  **Group by Date**: `./logs/%Y-%m-%d/%L.log`
    *   `logs/2026-03-02/INFO.log`
    *   `logs/2026-03-02/ERROR.log`
3.  **Flat Structure**: `./logs/app_%Y-%m-%d.log`
    *   `logs/app_2026-03-02.log`

## 🏗️ Architecture & Extension

DebugKit v3.1.0 adopts a flexible **Strategy Pattern**:

*   **Logger (Context)**: Handles log requests, formats messages, and dispatches them to all registered Sinks.
*   **LogSink (Strategy Interface)**: Defines the interface for log output.
*   **RotatingFileSink (Concrete Strategy)**: Implements log writing with file rotation and path patterns.

### Custom Sink Example

You can easily extend DebugKit to send logs to the console or other targets:

```cpp
// 1. Define your Sink
class ConsoleSink : public DebugTool::LogSink {
public:
    void log(const DebugTool::LogMessage& msg, const std::string& formattedMsg) override {
        // Output to console directly
        std::cout << formattedMsg << std::endl;
    }
};

// 2. Register Sink (Need to modify Logger::init in debug_tool.h or provide register interface)
// Current version uses RotatingFileSink by default. Future versions will expose addSink interface.
```

## 📝 Version History

*   **v3.1.0 (2026-03-02)**: 
    *   Added Path Pattern support.
    *   Implemented Double Rotation (Date + Size).
    *   Introduced LogSink Strategy Pattern.
*   **v2.0.0**: Async Logging Architecture Refactor.
*   **v1.0.0**: Initial Version.

---
**License**: MIT
**Author**: usr / AI Assistant
