#include <iostream>
#include <vector>
#include <chrono>
#include <cmath>
#include <iomanip>
#include <thread>
#include "tasksys.h"

// ============================================================
// Тооцоолол хийх Task класс
// ============================================================
class ComputeTask : public IRunnable
{
public:
    std::vector<double> results;
    int workload_intensity;

    ComputeTask(int num_tasks, int intensity)
        : results(num_tasks, 0.0), workload_intensity(intensity) {}

    void runTask(int taskID, int num_total_tasks) override
    {
        double val = 0.0;
        for (int i = 0; i < workload_intensity; ++i)
            val += std::sin(i * 0.01 + taskID) * std::cos(i * 0.02 + taskID);
        results[taskID] = val;
    }
};

// ============================================================
// Benchmark туслах функц
// ============================================================
void runBenchmark(ITaskSystem *system, IRunnable *task, int num_tasks, const std::string &label)
{
    std::cout << "Testing [" << label << "]..." << std::flush;
    auto start = std::chrono::high_resolution_clock::now();
    system->run(task, num_tasks);
    auto end = std::chrono::high_resolution_clock::now();
    std::chrono::duration<double> elapsed = end - start;
    std::cout << " Done. Time: " << std::fixed << std::setprecision(4)
              << elapsed.count() << "s" << std::endl;
}

// ============================================================
// Dependency Graph тест
//
//        A (128 tasks)
//       / \
//      B   C          B болон C нь A дуусахыг хүлээнэ
//    (2)  (6)
//       \ /
//        D (32 tasks) D нь B болон C хоёул дуусахыг хүлээнэ
//
// ============================================================
void runDependencyTest(ITaskSystem *system, const std::string &label)
{
    std::cout << "\n--- Dependency Test [" << label << "] ---" << std::endl;

    const int intensityA = 300;
    const int intensityB = 300;
    const int intensityC = 300;
    const int intensityD = 300;

    ComputeTask taskA(128, intensityA);
    ComputeTask taskB(2,   intensityB);
    ComputeTask taskC(6,   intensityC);
    ComputeTask taskD(32,  intensityD);

    auto total_start = std::chrono::high_resolution_clock::now();

    // A — dependency байхгүй, шууд ready
    auto t0 = std::chrono::high_resolution_clock::now();
    TaskID idA = system->runAsyncWithDeps(&taskA, 128, {});
    auto t1 = std::chrono::high_resolution_clock::now();
    std::chrono::duration<double> regA = t1 - t0;
    std::cout << "  [A] Burtgegdlee (128 tasks, dep=none)  "
              << std::fixed << std::setprecision(6) << regA.count() << "s" << std::endl;

    // B — A дуусахыг хүлээнэ
    TaskID idB = system->runAsyncWithDeps(&taskB, 2, {idA});
    std::cout << "  [B] Burtgegdlee (2 tasks,   dep=A)"   << std::endl;

    // C — A дуусахыг хүлээнэ
    TaskID idC = system->runAsyncWithDeps(&taskC, 6, {idA});
    std::cout << "  [C] Burtgegdlee (6 tasks,   dep=A)"   << std::endl;

    // D — B болон C хоёул дуусахыг хүлээнэ
    TaskID idD = system->runAsyncWithDeps(&taskD, 32, {idB, idC});
    std::cout << "  [D] Burtgegdlee (32 tasks,  dep=B,C)" << std::endl;

    std::cout << "  sync() huleej baina..." << std::flush;
    auto sync_start = std::chrono::high_resolution_clock::now();
    system->sync();
    auto sync_end = std::chrono::high_resolution_clock::now();
    std::chrono::duration<double> sync_time = sync_end - sync_start;

    auto total_end = std::chrono::high_resolution_clock::now();
    std::chrono::duration<double> total_time = total_end - total_start;

    std::cout << " Bugd duuslaa!" << std::endl;
    std::cout << "  sync() huleesen hugatsaa: " << std::fixed << std::setprecision(4)
              << sync_time.count() << "s" << std::endl;
    std::cout << "  Niit hugatsaa: " << total_time.count() << "s" << std::endl;

    // Үр дүнгийн баталгаажуулалт
    bool ok = true;
    for (int i = 0; i < 128; i++) if (taskA.results[i] == 0.0) { ok = false; break; }
    for (int i = 0; i < 2;   i++) if (taskB.results[i] == 0.0) { ok = false; break; }
    for (int i = 0; i < 6;   i++) if (taskC.results[i] == 0.0) { ok = false; break; }
    for (int i = 0; i < 32;  i++) if (taskD.results[i] == 0.0) { ok = false; break; }
    std::cout << "  Ur dun: " << (ok ? "Zov" : "Aldaa") << std::endl;
}

// ============================================================
// main
// ============================================================
int main()
{
    int num_threads = std::thread::hardware_concurrency();

    int num_tasks          = 5000;
    int workload_intensity = 200;

    std::cout << "========================================" << std::endl;
    std::cout << "  Task System Benchmark"                  << std::endl;
    std::cout << "  Threads: " << num_threads
              << "  Tasks: "   << num_tasks               << std::endl;
    std::cout << "========================================" << std::endl;

    ComputeTask task(num_tasks, workload_intensity);

    // ── Part A: Benchmark ────────────────────────────────────
    ITaskSystem *s1 = new TaskSystemSerial(num_threads);
    runBenchmark(s1, &task, num_tasks, "Serial System");
    delete s1;

    ITaskSystem *s2 = new TaskSystemParallelSpawn(num_threads);
    runBenchmark(s2, &task, num_tasks, "Parallel Spawn");
    delete s2;

    ITaskSystem *s3 = new TaskSystemParallelThreadPoolSpinning(num_threads);
    runBenchmark(s3, &task, num_tasks, "Parallel Spinning Pool");
    delete s3;

    ITaskSystem *s4 = new TaskSystemParallelThreadPoolSleeping(num_threads);
    runBenchmark(s4, &task, num_tasks, "Parallel Sleeping Pool");
    delete s4;

    // ── Part B: Dependency Graph тест ────────────────────────
    std::cout << "\n========================================" << std::endl;
    std::cout << "  Dependency Graph Test (A->B,C->D)"        << std::endl;
    std::cout << "========================================" << std::endl;
    std::cout << "  Butets:" << std::endl;
    std::cout << "    A (128 tasks)" << std::endl;
    std::cout << "   / \\" << std::endl;
    std::cout << "  B   C   <- A duusahiig huleene" << std::endl;
    std::cout << " (2) (6)" << std::endl;
    std::cout << "   \\ /" << std::endl;
    std::cout << "    D (32 tasks) <- B,C hoyul duusahiig huleene" << std::endl;

    ITaskSystem *s5 = new TaskSystemParallelThreadPoolSleeping(num_threads);
    runDependencyTest(s5, "Parallel Sleeping Pool");
    delete s5;

    return 0;
}