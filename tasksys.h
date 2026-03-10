#ifndef _TASKSYS_H
#define _TASKSYS_H

#include "itasksys.h"
#include <thread>
#include <vector>
#include <mutex>
#include <condition_variable>
#include <queue>
#include <unordered_map>

class TaskSystemSerial : public ITaskSystem
{
public:
    TaskSystemSerial(int num_threads);
    ~TaskSystemSerial();
    const char *name();
    void run(IRunnable *runnable, int num_total_tasks);
    TaskID runAsyncWithDeps(IRunnable *runnable, int num_total_tasks,
                            const std::vector<TaskID> &deps);
    void sync();
};

class TaskSystemParallelSpawn : public ITaskSystem
{
public:
    TaskSystemParallelSpawn(int num_threads);
    ~TaskSystemParallelSpawn();
    const char *name();
    void run(IRunnable *runnable, int num_total_tasks);
    TaskID runAsyncWithDeps(IRunnable *runnable, int num_total_tasks,
                            const std::vector<TaskID> &deps);
    void sync();
};

class TaskSystemParallelThreadPoolSpinning : public ITaskSystem
{
private:
    std::vector<std::thread> workers;
    std::mutex mtx;
    IRunnable* runnable;
    int totalTasks;
    int nextTask;
    int doneTasks;   // бодитоор дууссан task тоо
    bool stop;

public:
    TaskSystemParallelThreadPoolSpinning(int num_threads);
    ~TaskSystemParallelThreadPoolSpinning();
    const char *name();
    void run(IRunnable *runnable, int num_total_tasks);
    TaskID runAsyncWithDeps(IRunnable *runnable, int num_total_tasks,
                            const std::vector<TaskID> &deps);
    void sync();
};

struct BulkTask
{
    TaskID id;
    IRunnable *runnable;
    int numTasks;
    int nextTask;
    int finished;
    std::vector<TaskID> deps;
    int remainingDeps;
};

class TaskSystemParallelThreadPoolSleeping : public ITaskSystem
{
private:
    std::vector<std::thread> workers;
    std::mutex mtx;
    std::condition_variable cv;
    std::condition_variable done_cv;
    std::unordered_map<TaskID, BulkTask> tasks;
    std::queue<TaskID> readyQueue;
    std::unordered_map<TaskID, std::vector<TaskID>> dependents;
    TaskID nextTaskID;
    int totalRemainingTasks;
    bool stop;
    void workerLoop();

public:
    TaskSystemParallelThreadPoolSleeping(int num_threads);
    ~TaskSystemParallelThreadPoolSleeping();
    const char *name();
    void run(IRunnable *runnable, int num_total_tasks);
    TaskID runAsyncWithDeps(IRunnable *runnable, int num_total_tasks,
                            const std::vector<TaskID> &deps);
    void sync();
};

#endif