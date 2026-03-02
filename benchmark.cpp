#include "debug_tool.h"
#include <iostream>
#include <vector>
#include <chrono>
#include <thread>
#include <atomic>

const int NUM_THREADS = 4;
const int LOGS_PER_THREAD = 50000; // Total 200,000 logs

void async_logger_test() {
    std::cout << "Initializing Async Logger..." << std::endl;
    // Disable console, log to file
    DebugTool::configure("./logs/async_%Y-%m-%d.log", false); 
    
    auto start = std::chrono::high_resolution_clock::now();
    
    std::cout << "Starting " << NUM_THREADS << " threads..." << std::endl;
    DebugKit::Thread* threads[NUM_THREADS];
    for(int i=0; i<NUM_THREADS; ++i) {
        threads[i] = new DebugKit::Thread([i]() {
            for(int j=0; j<LOGS_PER_THREAD; ++j) {
                LOG_INFO("Thread-% log message %", i, j);
            }
        });
    }
    
    std::cout << "Waiting for threads..." << std::endl;
    for(int i=0; i<NUM_THREADS; ++i) {
        threads[i]->join();
        delete threads[i];
    }
    
    auto end_log_calls = std::chrono::high_resolution_clock::now();
    auto call_time = std::chrono::duration_cast<std::chrono::milliseconds>(end_log_calls - start).count();
    std::cout << "Async Logging Call Time (Main Threads Free): " << call_time << " ms" << std::endl;
    
    std::cout << "Throughput (Calls): " << (NUM_THREADS * LOGS_PER_THREAD * 1000.0 / call_time) << " logs/sec (to buffer)" << std::endl;
              
    std::cout << "Flushing..." << std::endl;
    DebugTool::shutdown(); // Wait for flush
    
    auto end_total = std::chrono::high_resolution_clock::now();
    auto total_time = std::chrono::duration_cast<std::chrono::milliseconds>(end_total - start).count();
    std::cout << "Total Time (including flush): " << total_time << " ms" << std::endl;
    std::cout << "Total Throughput (Disk I/O): " << (NUM_THREADS * LOGS_PER_THREAD * 1000.0 / total_time) << " logs/sec" << std::endl;
}

int main() {
    std::cout << "Running Benchmark (Logs: " << (NUM_THREADS * LOGS_PER_THREAD) << ")...\n";
    
    DebugTool::setEnabled(true);
    try {
        async_logger_test();
    } catch (const std::exception& e) {
        std::cerr << "Exception: " << e.what() << std::endl;
    } catch (...) {
        std::cerr << "Unknown exception" << std::endl;
    }
    
    return 0;
}
