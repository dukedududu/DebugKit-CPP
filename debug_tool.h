/**
 * @file debug_tool.h
 * @brief High-performance Asynchronous Logging Library (Header-Only)
 *        高性能异步日志库 (单头文件)
 * @author usr (Refactored by AI Assistant)
 * @date 2026-03-02
 * @version 3.1.0
 * 
 * Features / 特性:
 * - Asynchronous Logging / 异步日志 (后台线程)
 * - Thread-Safe / 线程安全
 * - Pluggable Sinks / 可插拔输出槽 (支持策略模式)
 * - Path Pattern / 路径模板 (支持 %Y, %m, %d, %L 等占位符)
 * - Double Rotation / 双重轮转 (基于日期 + 文件大小)
 * - Fast Formatting / 极速格式化
 * - Cross-Platform / 跨平台 (Windows/Linux)
 * - C++17 Required / 需要 C++17
 */

#ifndef DEBUG_TOOL_H_
#define DEBUG_TOOL_H_

// Ensure Windows Vista+ APIs for ConditionVariable
// 确保 Windows Vista+ API 以支持 ConditionVariable
#ifdef _WIN32
    #ifndef _WIN32_WINNT
    #define _WIN32_WINNT 0x0600
    #endif
#endif

#include <iostream>
#include <sstream>
#include <string>
#include <vector>
#include <iomanip>
#include <fstream>
#include <ctime>
#include <queue>
#include <atomic>
#include <memory>
#include <functional>
#include <algorithm>
#include <type_traits>
#include <map>
#include <chrono>
#include <csignal>
#include <thread>

// Platform specific headers
// 平台特定头文件
#ifdef _WIN32
    #include <direct.h>
    #include <io.h>
    #define ACCESS _access
    #define MKDIR(dir) _mkdir(dir)
    #ifndef WIN32_LEAN_AND_MEAN
    #define WIN32_LEAN_AND_MEAN
    #endif
    #include <windows.h>
    #include <process.h> // for _beginthreadex
    #ifdef ERROR
        #undef ERROR
    #endif
#else
    #include <sys/stat.h>
    #include <unistd.h>
    #include <pthread.h>
    #include <mutex>
    #include <condition_variable>
    #include <thread>
    #define ACCESS access
    #define MKDIR(dir) mkdir(dir, 0777)
#endif

namespace DebugKit {

// ==========================================
// Core Definitions / 核心定义
// ==========================================

/**
 * @brief Log Level Enumeration
 *        日志等级枚举
 */
enum class LogLevel {
    INFO,
    WARNING,
    ERROR
};

inline unsigned long getCurrentThreadId() {
#ifdef _WIN32
    return GetCurrentThreadId();
#else
    return (unsigned long)pthread_self();
#endif
}

/**
 * @brief Log Message Structure
 *        日志消息结构体
 */
struct LogMessage {
    LogLevel level;          ///< Log Level / 日志等级
    std::string file;        ///< Source Filename / 源文件名
    int line;                ///< Line Number / 行号
    std::string message;     ///< Log Content / 日志内容
    std::time_t timestamp;   ///< Timestamp / 时间戳
    unsigned long threadId;  ///< Thread ID / 线程 ID
    
    LogMessage(LogLevel l, const std::string& f, int ln, std::string msg)
        : level(l), file(f), line(ln), message(std::move(msg)), timestamp(std::time(nullptr)), threadId(getCurrentThreadId()) {}
};

// ==========================================
// Thread Safety Abstraction Layer / 线程安全抽象层
// ==========================================

// Check if we have std::thread support
// 检查是否有标准库线程支持
#if defined(_WIN32) && defined(__MINGW32__)
    // Force Win32 threads for MinGW to avoid std::thread issues
    // 强制在 MinGW 上使用 Win32 线程以避免 std::thread 问题
    #define USE_WIN32_THREADS
#elif defined(_WIN32) && (defined(__MINGW32__) && !defined(_GLIBCXX_HAS_GTHREADS))
    #define USE_WIN32_THREADS
#endif

#ifdef USE_WIN32_THREADS
    // Windows Implementation (MinGW fallback)
    // Windows 原生实现 (MinGW 回退方案)
    class Mutex {
        CRITICAL_SECTION cs;
    public:
        Mutex() { InitializeCriticalSection(&cs); }
        ~Mutex() { DeleteCriticalSection(&cs); }
        void lock() { EnterCriticalSection(&cs); }
        void unlock() { LeaveCriticalSection(&cs); }
        CRITICAL_SECTION* native_handle() { return &cs; }
        Mutex(const Mutex&) = delete;
        Mutex& operator=(const Mutex&) = delete;
    };

    class LockGuard {
        Mutex& m;
    public:
        LockGuard(Mutex& mutex) : m(mutex) { m.lock(); }
        ~LockGuard() { m.unlock(); }
    };

    class UniqueLock {
        Mutex& m;
        bool locked;
    public:
        UniqueLock(Mutex& mutex) : m(mutex), locked(true) { m.lock(); }
        ~UniqueLock() { if(locked) m.unlock(); }
        void lock() { if(!locked) { m.lock(); locked=true; } }
        void unlock() { if(locked) { m.unlock(); locked=false; } }
        Mutex& mutex() { return m; }
    };

    class ConditionVariable {
        CONDITION_VARIABLE cv;
    public:
        ConditionVariable() { InitializeConditionVariable(&cv); }
        void notify_one() { WakeConditionVariable(&cv); }
        void notify_all() { WakeAllConditionVariable(&cv); }
        void wait(UniqueLock& lock, std::function<bool()> predicate) {
            while (!predicate()) {
                SleepConditionVariableCS(&cv, lock.mutex().native_handle(), INFINITE);
            }
        }
        ConditionVariable(const ConditionVariable&) = delete;
        ConditionVariable& operator=(const ConditionVariable&) = delete;
    };

    class Thread {
        HANDLE hThread;
        unsigned int threadId;

        static unsigned __stdcall threadEntry(void* p) {
            auto func = static_cast<std::function<void()>*>(p);
            try {
                (*func)();
            } catch (...) {}
            delete func;
            return 0;
        }

    public:
        Thread() : hThread(nullptr), threadId(0) {}
        
        template<typename Function, typename... Args>
        Thread(Function&& f, Args&&... args) {
            auto bound_func = new std::function<void()>(std::bind(std::forward<Function>(f), std::forward<Args>(args)...));
            
            hThread = (HANDLE)_beginthreadex(nullptr, 0, threadEntry, bound_func, 0, &threadId);
        }

        Thread(Thread&& other) noexcept : hThread(other.hThread), threadId(other.threadId) {
            other.hThread = nullptr;
            other.threadId = 0;
        }

        Thread& operator=(Thread&& other) noexcept {
            if (this != &other) {
                if (joinable()) CloseHandle(hThread);
                hThread = other.hThread;
                threadId = other.threadId;
                other.hThread = nullptr;
                other.threadId = 0;
            }
            return *this;
        }

        ~Thread() {
            if (joinable()) CloseHandle(hThread);
        }

        bool joinable() const { return hThread != nullptr; }
        
        void join() {
            if (joinable()) {
                WaitForSingleObject(hThread, INFINITE);
                CloseHandle(hThread);
                hThread = nullptr;
                threadId = 0;
            }
        }
        
        Thread(const Thread&) = delete;
        Thread& operator=(const Thread&) = delete;
    };

    inline void SleepMs(int ms) { Sleep(ms); }

#else
    // Standard C++ Implementation
    // 标准 C++ 实现
    using Mutex = std::mutex;
    using LockGuard = std::lock_guard<std::mutex>;
    using UniqueLock = std::unique_lock<std::mutex>;
    using ConditionVariable = std::condition_variable;
    using Thread = std::thread;
    
    inline void SleepMs(int ms) { 
        std::this_thread::sleep_for(std::chrono::milliseconds(ms)); 
    }
#endif

// ==========================================
// Formatting Helper (Fast) / 极速格式化助手
// ==========================================

    // Forward declaration
    template<typename T>
    std::string toString(const T& val);

    // Container support
    template<typename T>
    std::string toString(const std::vector<T>& vec) {
        std::ostringstream oss;
        oss << "[";
        for (size_t i = 0; i < vec.size(); ++i) {
            oss << toString(vec[i]);
            if (i < vec.size() - 1) oss << ", ";
        }
        oss << "]";
        return oss.str();
    }

    template<typename K, typename V>
    std::string toString(const std::map<K, V>& map) {
        std::ostringstream oss;
        oss << "{";
        auto it = map.begin();
        while (it != map.end()) {
            oss << toString(it->first) << ": " << toString(it->second);
            if (++it != map.end()) oss << ", ";
        }
        oss << "}";
        return oss.str();
    }

    template<typename T>
    std::string toString(const T& val) {
        if constexpr (std::is_arithmetic_v<T>) {
            return std::to_string(val);
        } else {
            std::ostringstream oss;
            oss << val;
            return oss.str();
        }
    }

namespace Fmt {

    /**
     * @brief Convert value to string
     *        将值转换为字符串
     */
    template<typename T>
    inline std::string toString(const T& val) {
        return DebugKit::toString(val);
    }

    inline std::string toString(const char* val) { return std::string(val); }
    inline std::string toString(const std::string& val) { return val; }

    /**
     * @brief Recursive format helper
     *        递归格式化助手
     */
    template<typename T>
    std::string formatRecursive(const std::string& fmt, const T& value) {
        size_t pos = fmt.find("%");
        if (pos == std::string::npos) return fmt;
        return fmt.substr(0, pos) + toString(value) + fmt.substr(pos + 1);
    }

    template<typename T, typename... Args>
    std::string formatRecursive(const std::string& fmt, const T& first, Args&&... args) {
        size_t pos = fmt.find("%");
        if (pos == std::string::npos) return fmt;
        return fmt.substr(0, pos) + toString(first) + formatRecursive(fmt.substr(pos + 1), std::forward<Args>(args)...);
    }

    /**
     * @brief Format string with arguments
     *        格式化字符串
     * @param fmt Format string with '%' placeholders / 包含 '%' 占位符的格式字符串
     * @param args Arguments to replace placeholders / 用于替换占位符的参数
     */
    template<typename... Args>
    std::string format(const std::string& fmt, Args&&... args) {
        if constexpr (sizeof...(args) == 0) return fmt;
        else return formatRecursive(fmt, std::forward<Args>(args)...);
    }
}

// ==========================================
// Sink Interface / 输出槽接口
// ==========================================

/**
 * @brief Abstract Log Sink Base Class
 *        抽象日志输出槽基类 (策略模式)
 */
class LogSink {
public:
    virtual ~LogSink() = default;
    
    /**
     * @brief Core log method
     *        核心日志方法
     * @param msg Raw log message / 原始日志消息
     * @param formattedMsg Formatted log string / 已格式化的日志字符串
     */
    virtual void log(const LogMessage& msg, const std::string& formattedMsg) = 0;
    
    /**
     * @brief Flush output buffer
     *        刷新输出缓冲区
     */
    virtual void flush() {}
};

/**
 * @brief Console Output Sink
 *        控制台输出槽
 */
class ConsoleSink : public LogSink {
    Mutex mutex_;
public:
    void log(const LogMessage& msg, const std::string& formattedMsg) override {
        LockGuard lock(mutex_);
        
#ifdef _WIN32
        HANDLE hConsole = GetStdHandle(STD_OUTPUT_HANDLE);
        WORD color = 7; // Default White
        switch(msg.level) {
            case LogLevel::INFO:    color = 10; break; // Light Green
            case LogLevel::WARNING: color = 14; break; // Light Yellow
            case LogLevel::ERROR:   color = 12; break; // Light Red
        }
        SetConsoleTextAttribute(hConsole, color);
        std::cout << formattedMsg << std::endl;
        SetConsoleTextAttribute(hConsole, 7); // Reset
#else
        const char* colorCode = "\033[0m";
        switch(msg.level) {
            case LogLevel::INFO:    colorCode = "\033[32m"; break; // Green
            case LogLevel::WARNING: colorCode = "\033[33m"; break; // Yellow
            case LogLevel::ERROR:   colorCode = "\033[31m"; break; // Red
        }
        std::cout << colorCode << formattedMsg << "\033[0m" << std::endl;
#endif
    }
};

/**
 * @brief Rotating File Sink (Supports Date & Size rotation)
 *        轮转文件输出槽 (支持日期和大小轮转)
 */
class RotatingFileSink : public LogSink {
public:
    /**
     * @brief Constructor
     *        构造函数
     * @param pattern File path pattern (e.g. "logs/%L/%Y-%m-%d.log") / 文件路径模板
     * @param maxBytes Max file size in bytes (Default 10MB) / 单个文件最大字节数
     */
    RotatingFileSink(const std::string& pattern, size_t maxBytes = 10 * 1024 * 1024) 
        : pattern_(pattern), maxBytes_(maxBytes), currentBytes_(0) {
    }

    void log(const LogMessage& msg, const std::string& formattedMsg) override {
        std::tm localTime;
        getSafeLocalTime(msg.timestamp, localTime);
        
        // 1. Generate target filename from pattern
        // 1. 根据模板生成目标文件名
        std::string targetPath = generateFilename(pattern_, localTime, msg.level);
        
        // 2. Check if rotation is needed
        // 2. 检查是否需要轮转
        rotateIfNeeded(targetPath, formattedMsg.size());

        // 3. Write to file
        // 3. 写入文件
        if (fileStream_.is_open()) {
            fileStream_ << formattedMsg << "\n";
            currentBytes_ += formattedMsg.size() + 1; // +1 for newline
        }
    }

    void flush() override {
        if (fileStream_.is_open()) {
            fileStream_.flush();
        }
    }

private:
    std::string pattern_;
    size_t maxBytes_;
    size_t currentBytes_;
    std::ofstream fileStream_;
    std::string currentBaseFilename_; // Filename without index suffix / 不带索引后缀的文件名
    int currentFileIndex_ = 0;

    /**
     * @brief Ensure directory exists (Recursive)
     *        确保目录存在 (递归创建)
     */
    void ensureDirectory(const std::string& path) {
        size_t pos = 0;
        while ((pos = path.find_first_of("/\\", pos)) != std::string::npos) {
            std::string subDir = path.substr(0, pos++);
            if (subDir.empty()) continue;
            if (ACCESS(subDir.c_str(), 0) != 0) {
                MKDIR(subDir.c_str());
            }
        }
        // Create the last directory component if path ends with slash
        // 如果路径以斜杠结尾，创建最后一个目录组件
        if (pos < path.length() && (path.back() == '/' || path.back() == '\\')) {
             if (ACCESS(path.c_str(), 0) != 0) {
                MKDIR(path.c_str());
            }
        }
    }

    /**
     * @brief Get Thread-Safe Local Time
     *        获取线程安全的本地时间
     */
    void getSafeLocalTime(const std::time_t& time, std::tm& tmOut) {
#if defined(_WIN32)
        #ifdef __MINGW32__
             tmOut = *std::localtime(&time); 
        #else
             localtime_s(&tmOut, &time);
        #endif
#else
        localtime_r(&time, &tmOut);
#endif
    }

    /**
     * @brief Pad integer with zero
     *        整数补零
     */
    std::string padZero(int value, int width = 2) {
        std::ostringstream oss;
        oss << std::setw(width) << std::setfill('0') << value;
        return oss.str();
    }

    /**
     * @brief Replace all occurrences of a substring
     *        替换所有子串
     */
    void replaceAll(std::string& str, const std::string& from, const std::string& to) {
        if(from.empty()) return;
        size_t start_pos = 0;
        while((start_pos = str.find(from, start_pos)) != std::string::npos) {
            str.replace(start_pos, from.length(), to);
            start_pos += to.length();
        }
    }

    /**
     * @brief Generate filename from pattern
     *        根据模板生成文件名
     */
    std::string generateFilename(std::string pattern, const std::tm& time, LogLevel level) {
        // Replace Date
        replaceAll(pattern, "%Y", std::to_string(time.tm_year + 1900));
        replaceAll(pattern, "%m", padZero(time.tm_mon + 1));
        replaceAll(pattern, "%d", padZero(time.tm_mday));

        // Replace Level
        std::string levelStr;
        switch(level) {
            case LogLevel::INFO:    levelStr = "INFO"; break;
            case LogLevel::WARNING: levelStr = "WARNING"; break;
            case LogLevel::ERROR:   levelStr = "ERROR"; break;
        }
        replaceAll(pattern, "%L", levelStr);
        
        return pattern;
    }

    /**
     * @brief Check and execute rotation logic
     *        检查并执行轮转逻辑
     */
    void rotateIfNeeded(const std::string& targetBaseFilename, size_t msgSize) {
        bool needsRotation = false;

        // 1. Check if base filename changed (e.g. Date changed or Level changed)
        // 1. 检查基础文件名是否变更 (例如日期变更或等级变更)
        if (targetBaseFilename != currentBaseFilename_) {
            currentBaseFilename_ = targetBaseFilename;
            currentFileIndex_ = 0; // Reset index for new file group / 重置索引
            needsRotation = true;
        }
        // 2. Check size limit
        // 2. 检查大小限制
        else if (fileStream_.is_open() && (currentBytes_ + msgSize > maxBytes_)) {
            currentFileIndex_++;
            needsRotation = true;
        }
        // 3. Initial open
        // 3. 初始打开
        else if (!fileStream_.is_open()) {
            needsRotation = true;
        }

        if (needsRotation) {
            if (fileStream_.is_open()) {
                fileStream_.close();
            }

            // Ensure directory exists for new file
            // 确保新文件的目录存在
            ensureDirectory(currentBaseFilename_);

            // Construct full filename with index suffix if needed
            // 构建完整文件名 (如果需要，添加索引后缀)
            std::string finalFilename = currentBaseFilename_;
            if (currentFileIndex_ > 0) {
                // Insert index before extension
                // 在扩展名前插入索引
                size_t dotPos = finalFilename.rfind('.');
                if (dotPos != std::string::npos) {
                    finalFilename.insert(dotPos, "_" + std::to_string(currentFileIndex_));
                } else {
                    finalFilename += "_" + std::to_string(currentFileIndex_);
                }
            }
            
            // Open file in append mode
            // 以追加模式打开文件
            fileStream_.open(finalFilename, std::ios::app);
            if (fileStream_.is_open()) {
                currentBytes_ = (size_t)fileStream_.tellp();
            }
        }
    }
};

// ==========================================
// Async Logger Implementation / 异步日志器实现
// ==========================================

class Logger {
public:
    static Logger& getInstance() {
        static Logger instance;
        return instance;
    }

    void setLevel(LogLevel level) { logLevel_ = level; }
    void setEnabled(bool enabled) { isEnabled_ = enabled; }
    
    // Sink Management / 输出槽管理
    void addSink(std::shared_ptr<LogSink> sink) {
        LockGuard lock(sinksMutex_);
        sinks_.push_back(sink);
    }

    void clearSinks() {
        LockGuard lock(sinksMutex_);
        sinks_.clear();
    }

    // Default Configuration Helper / 默认配置助手
    void configureDefault(const std::string& pattern = "./logs/%Y-%m-%d.log", bool console = true) {
        clearSinks();
        if (console) {
            addSink(std::make_shared<ConsoleSink>());
        }
        addSink(std::make_shared<RotatingFileSink>(pattern));
    }

    template<typename... Args>
    void log(LogLevel level, const char* file, int line, const std::string& fmt, Args&&... args) {
        if (!isEnabled_ || level < logLevel_) return;

        try {
            // Use Fast Format / 使用极速格式化
            std::string msg = Fmt::format(fmt, std::forward<Args>(args)...);
            
            {
                LockGuard lock(queueMutex_);
                logQueue_.emplace(level, file ? file : "", line, std::move(msg));
            }
            queueCV_.notify_one();
        } catch (...) {}
    }

    void stop() {
        {
            LockGuard lock(queueMutex_);
            isRunning_ = false;
        }
        queueCV_.notify_all();
        if (workerThread_.joinable()) {
            workerThread_.join();
        }
    }

    // ==========================================
    // Crash Handler / 崩溃处理
    // ==========================================
    
    void installCrashSignals() {
        std::signal(SIGSEGV, signalHandler); // Segmentation fault
        std::signal(SIGABRT, signalHandler); // Abort
        std::signal(SIGFPE,  signalHandler); // Floating point exception
        std::signal(SIGILL,  signalHandler); // Illegal instruction
        std::signal(SIGTERM, signalHandler); // Termination request
#ifdef _WIN32
        std::signal(SIGINT,  signalHandler); // Interactive attention
#endif
    }

private:
    static void signalHandler(int signal) {
        const char* signalName = "Unknown Signal";
        switch(signal) {
            case SIGSEGV: signalName = "SIGSEGV (Segmentation Fault)"; break;
            case SIGABRT: signalName = "SIGABRT (Abort)"; break;
            case SIGFPE:  signalName = "SIGFPE (Floating Point Exception)"; break;
            case SIGILL:  signalName = "SIGILL (Illegal Instruction)"; break;
            case SIGTERM: signalName = "SIGTERM (Termination Request)"; break;
#ifdef _WIN32
            case SIGINT:  signalName = "SIGINT (Interactive Attention)"; break;
#endif
        }

        // Emergency log to console
        std::cerr << "\n\n!!! CRASH DETECTED !!!\n";
        std::cerr << "Signal: " << signalName << "\n";
        
        // Try to log to file if possible (unsafe but better than nothing)
        // 尝试记录到文件 (不安全，但在崩溃时比什么都没有强)
        try {
            Logger& logger = getInstance();
            // Force flush all sinks
            // 强制刷新所有输出槽
            logger.emergencyFlush();
            
            // Log crash info (sync write directly to sinks to ensure persistence)
            // 记录崩溃信息 (同步直接写入 Sink 以确保持久化)
            LogMessage crashMsg(LogLevel::ERROR, "CRASH_HANDLER", 0, 
                std::string("Application crashed with signal: ") + signalName);
            
            // We can't use the normal worker thread loop here, accessing sinks directly
            // 我们不能在这里使用正常的工作线程循环，直接访问 Sinks
            // Note: This is technically not async-signal-safe, but we are crashing anyway.
            // 注意：这在技术上不是异步信号安全的，但反正我们要崩溃了。
            
            // Format message manually
        std::tm localTime;
#if defined(_WIN32)
        #ifdef __MINGW32__
             localTime = *std::localtime(&crashMsg.timestamp); 
        #else
             localtime_s(&localTime, &crashMsg.timestamp);
        #endif
#else
        localtime_r(&crashMsg.timestamp, &localTime);
#endif
        char timeStr[32];
        std::strftime(timeStr, sizeof(timeStr), "%Y-%m-%d %H:%M:%S", &localTime);
        std::string formattedMsg = std::string(timeStr) + " [FATAL] CRASH_HANDLER:0 - " + crashMsg.message;

        for(auto& sink : logger.sinks_) {
            if(sink) {
                sink->log(crashMsg, formattedMsg);
                sink->flush();
            }
        }
    } catch (...) {
        std::cerr << "Failed to log crash info.\n";
    }

    // Restore default handler and raise again to generate core dump or let OS handle it
    // 恢复默认处理程序并再次引发信号，以生成核心转储或让操作系统处理
    std::signal(signal, SIG_DFL);
    std::raise(signal);
}

// Helper method for emergency flush
void emergencyFlush() {
    // Best effort flush
    LockGuard lock(sinksMutex_);
    for(auto& sink : sinks_) {
        if(sink) sink->flush();
    }
}

    Logger() : isRunning_(true) {
        // Default configuration on startup
        // 启动时默认配置
        configureDefault();
        workerThread_ = Thread(&Logger::workerLoop, this);
    }

    ~Logger() {
        stop();
    }

    Logger(const Logger&) = delete;
    Logger& operator=(const Logger&) = delete;

    void workerLoop() {
        while (true) {
            std::vector<LogMessage> processingBuffer;
            
            {
                UniqueLock lock(queueMutex_);
                queueCV_.wait(lock, [this] { return !logQueue_.empty() || !isRunning_; });

                if (!isRunning_ && logQueue_.empty()) break;

                while (!logQueue_.empty()) {
                    processingBuffer.emplace_back(std::move(logQueue_.front()));
                    logQueue_.pop();
                }
            }

            if (processingBuffer.empty()) continue;

            for (const auto& msg : processingBuffer) {
                processLogMessage(msg);
            }
            
            // Flush all sinks
            // 刷新所有输出槽
            {
                LockGuard lock(sinksMutex_);
                for(auto& sink : sinks_) {
                    sink->flush();
                }
            }
        }
    }

    void processLogMessage(const LogMessage& msg) {
        std::tm localTime;
#if defined(_WIN32)
        #ifdef __MINGW32__
             localTime = *std::localtime(&msg.timestamp); 
        #else
             localtime_s(&localTime, &msg.timestamp);
        #endif
#else
        localtime_r(&msg.timestamp, &localTime);
#endif
        
        char timeStr[32];
        std::strftime(timeStr, sizeof(timeStr), "%Y-%m-%d %H:%M:%S", &localTime);

        std::string levelStr;
        switch (msg.level) {
            case LogLevel::INFO: levelStr = "[INFO]"; break;
            case LogLevel::WARNING: levelStr = "[WARNING]"; break;
            case LogLevel::ERROR: levelStr = "[ERROR]"; break;
        }

        // Fast string concatenation / 快速字符串拼接
        std::ostringstream ssTid;
        ssTid << msg.threadId;
        std::string fullLogLine = std::string(timeStr) + " " + levelStr + " [" + ssTid.str() + "] ";
        if (!msg.file.empty()) {
            fullLogLine += msg.file + ":" + std::to_string(msg.line) + " - ";
        } else {
            fullLogLine += "- ";
        }
        fullLogLine += msg.message;

        // Dispatch to Sinks / 分发给输出槽
        {
            LockGuard lock(sinksMutex_);
            for(auto& sink : sinks_) {
                sink->log(msg, fullLogLine);
            }
        }
    }

    std::atomic<LogLevel> logLevel_{LogLevel::INFO};
    std::atomic<bool> isEnabled_{false};
    
    Thread workerThread_;
    Mutex queueMutex_;
    ConditionVariable queueCV_;
    std::queue<LogMessage> logQueue_;
    std::atomic<bool> isRunning_;

    Mutex sinksMutex_;
    std::vector<std::shared_ptr<LogSink>> sinks_;
};

// ==========================================
// Debug Utilities / 调试工具集
// ==========================================

/**
 * @brief Scoped Timer for performance measurement
 *        作用域计时器，用于性能测量
 */
class ScopedTimer {
public:
    ScopedTimer(const std::string& name, const char* file, int line, LogLevel level = LogLevel::INFO)
        : name_(name), file_(file), line_(line), level_(level), start_(std::chrono::high_resolution_clock::now()) {}

    ~ScopedTimer() {
        auto end = std::chrono::high_resolution_clock::now();
        auto duration = std::chrono::duration_cast<std::chrono::microseconds>(end - start_).count();
        double ms = duration / 1000.0;
        
        Logger::getInstance().log(level_, file_, line_, "[Timer] % took % ms", name_, ms);
    }

private:
    std::string name_;
    const char* file_;
    int line_;
    LogLevel level_;
    std::chrono::time_point<std::chrono::high_resolution_clock> start_;
};

/**
 * @brief Hex Dump Utility
 *        十六进制转储工具
 */
inline std::string toHex(const void* data, size_t size) {
    const unsigned char* p = static_cast<const unsigned char*>(data);
    std::ostringstream oss;
    for (size_t i = 0; i < size; ++i) {
        oss << std::hex << std::setw(2) << std::setfill('0') << (int)p[i] << " ";
        if ((i + 1) % 16 == 0) oss << "\n";
    }
    return oss.str();
}

} // namespace DebugKit

// ==========================================
// Public API Wrapper / 公共 API 封装
// ==========================================

class DebugTool {
public:
    using LogLevel = DebugKit::LogLevel;

    /**
     * @brief Set Log Level
     *        设置日志等级
     */
    static void setLogLevel(LogLevel level) {
        DebugKit::Logger::getInstance().setLevel(level);
    }

    /**
     * @brief Enable/Disable Logger
     *        启用/禁用日志
     */
    static void setEnabled(bool enabled) {
        DebugKit::Logger::getInstance().setEnabled(enabled);
    }
    
    /**
     * @brief Configure Logger (Convenience Method)
     *        配置日志器 (便捷方法)
     * @param pattern Path pattern (e.g., "./logs/%L/%Y-%m-%d.log") / 路径模板
     * @param console Enable console output / 启用控制台输出
     */
    static void configure(const std::string& pattern = "./logs/%Y-%m-%d.log", bool console = true) {
        DebugKit::Logger::getInstance().configureDefault(pattern, console);
    }
    
    /**
     * @brief Add Custom Sink
     *        添加自定义输出槽
     */
    static void addSink(std::shared_ptr<DebugKit::LogSink> sink) {
        DebugKit::Logger::getInstance().addSink(sink);
    }

    static bool getIsEnabled() { return true; }

    static void ensureLogDirectoryExists() {}

    /**
     * @brief Log a message
     *        记录一条日志
     */
    template<typename... Args>
    static void log(LogLevel level, const char* file, int line, const std::string& fmt, Args&&... args) {
        DebugKit::Logger::getInstance().log(level, file, line, fmt, std::forward<Args>(args)...);
    }
    
    /**
     * @brief Log Binary Data (Hex Dump)
     *        记录二进制数据 (十六进制转储)
     */
    static void logHex(LogLevel level, const char* file, int line, const std::string& desc, const void* data, size_t size) {
        std::string hexStr = DebugKit::toHex(data, size);
        log(level, file, line, "%:\n%", desc, hexStr);
    }

    /**
     * @brief Shutdown logger (Flush and join thread)
     *        关闭日志器 (刷新并等待线程结束)
     */
    static void shutdown() {
        DebugKit::Logger::getInstance().stop();
    }

    /**
     * @brief Install Crash Handler
     *        安装崩溃处理程序
     */
    static void installCrashHandler() {
        DebugKit::Logger::getInstance().installCrashSignals();
    }
};

/**
 * @brief Scoped Timer Wrapper
 *        作用域计时器封装
 */
using DebugTimer = DebugKit::ScopedTimer;

/**
 * @brief Assertion Macro
 *        断言宏
 */
#define DEBUG_ASSERT(condition, message) \
    do { \
        if (!(condition)) { \
            DebugTool::log(DebugTool::LogLevel::ERROR, __FILE__, __LINE__, "ASSERTION FAILED: %", message); \
            DebugTool::shutdown(); \
            std::abort(); \
        } \
    } while(0)

// ==========================================
// Convenience Macros / 便捷宏
// ==========================================

// Standard Logging Macros
// 标准日志宏
#define LOG_INFO(...)    DebugTool::log(DebugTool::LogLevel::INFO,    __FILE__, __LINE__, __VA_ARGS__)
#define LOG_WARN(...)    DebugTool::log(DebugTool::LogLevel::WARNING, __FILE__, __LINE__, __VA_ARGS__)
#define LOG_ERROR(...)   DebugTool::log(DebugTool::LogLevel::ERROR,   __FILE__, __LINE__, __VA_ARGS__)

// Hex Dump Macro
// 十六进制打印宏
#define LOG_HEX(desc, data, size) DebugTool::logHex(DebugTool::LogLevel::INFO, __FILE__, __LINE__, desc, data, size)

// Scoped Timer Macro
// 作用域计时器宏
#define LOG_TIMER(name)  DebugTimer timer_##__LINE__(name, __FILE__, __LINE__)


#endif // DEBUG_TOOL_H_
