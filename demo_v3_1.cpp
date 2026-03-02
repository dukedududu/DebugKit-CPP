#include "debug_tool.h"
#include <vector>
#include <string>
#include <map>
#include <thread>

// 模拟一个耗时的操作
void simulateWork() {
    LOG_TIMER("SimulateWork"); // 自动计时 (RAII)
    DebugTool::log(DebugTool::LogLevel::INFO, __FILE__, __LINE__, "Start working...");
    DebugKit::SleepMs(100);
}

int main() {
    // 1. 初始化配置
    DebugTool::setEnabled(true);
    DebugTool::configure("./logs/%L/%Y-%m-%d_demo.log", true);

    DebugTool::log(DebugTool::LogLevel::INFO, __FILE__, __LINE__, "=== DebugKit v3.1.0 Feature Demo ===");

    // 2. 测试 Hex Dump (十六进制查看)
    std::vector<uint8_t> binaryData = {0xDE, 0xAD, 0xBE, 0xEF, 0x00, 0x01, 0x02, 0x03};
    LOG_HEX("Magic Header", binaryData.data(), binaryData.size());

    // 3. 测试 Scoped Timer (性能耗时统计)
    simulateWork();

    // 4. 测试 ASSERT (断言)
    // 注意：ASSERT 失败会终止程序，所以这里演示一个成功的 ASSERT
    int value = 42;
    DEBUG_ASSERT(value == 42, "Value must be 42");
    LOG_INFO("Assertion passed!");

    // 5. 测试容器直接打印 (Container Support)
    std::vector<int> vec = {1, 2, 3, 4, 5};
    std::map<std::string, int> map = {{"Apple", 1}, {"Banana", 2}};
    LOG_INFO("Vector: %", vec);
    LOG_INFO("Map: %", map);

    // 6. 测试多线程与彩色日志 (Multi-thread & Color)
    LOG_WARN("This is a WARNING message (Yellow)");
    LOG_ERROR("This is an ERROR message (Red)");
    
    // Use DebugKit::Thread instead of std::thread for better compatibility
    DebugKit::Thread t([]{
        LOG_INFO("Hello from worker thread! Check Thread ID.");
    });
    t.join();

    // Uncomment to test crash handler:
    // DebugTool::installCrashHandler();
    // int* p = nullptr; *p = 0; // Trigger SIGSEGV

    // Uncomment to test failure:
    // DEBUG_ASSERT(value == 0, "Value must be 0");

    LOG_INFO("Demo finished successfully.");
    DebugTool::shutdown();
    return 0;
}
