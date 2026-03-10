#include "tasksys.h"
#include <algorithm>

IRunnable::~IRunnable() {}

/*
 * ================================================================
 * Serial task system implementation
 * ================================================================
 */

const char *TaskSystemSerial::name() 
{ 
    return "Serial"; 
}

TaskSystemSerial::TaskSystemSerial(int num_threads) : ITaskSystem(num_threads) 
{
}

TaskSystemSerial::~TaskSystemSerial() {}

void TaskSystemSerial::run(IRunnable *runnable, int num_total_tasks)
{
    for (int i = 0; i < num_total_tasks; i++)
    {
        runnable->runTask(i, num_total_tasks);
    }
}

TaskID TaskSystemSerial::runAsyncWithDeps(IRunnable *runnable, int num_total_tasks,
                                          const std::vector<TaskID> &deps)
{
    // You do not need to implement this method.
    run(runnable, num_total_tasks);
    return 0;
}

void TaskSystemSerial::sync() 
{
    // You do not need to implement this method.
}

/*
 * ================================================================
 * Parallel Task System Implementation
 * ================================================================
 */

const char *TaskSystemParallelSpawn::name() 
{ 
    return "Parallel + Always Spawn"; 
}

TaskSystemParallelSpawn::TaskSystemParallelSpawn(int num_threads) : ITaskSystem(num_threads) 
{
    //
    // TODO: CSM306 student implementations may decide to perform setup
    // operations (such as thread pool construction) here.
    // Implementations are free to add new class member variables
    // (requiring changes to tasksys.h).
    //
}

TaskSystemParallelSpawn::~TaskSystemParallelSpawn() {}

void TaskSystemParallelSpawn::run(IRunnable *runnable, int num_total_tasks)
{
    //
    // TODO: CSM306 students will modify the implementation of this
    // method in Part A.  The implementation provided below runs all
    // tasks sequentially on the calling thread.
    //
    int chunk = (num_total_tasks + num_threads - 1) / num_threads;

    std::vector<std::thread> threads;

    for (int t = 0; t < num_threads; t++)
    {
        int start = t * chunk;
        int end   = std::min(start + chunk, num_total_tasks);
        if (start >= end) break;

        threads.emplace_back(
            [](IRunnable *r, int s, int e, int total) {
                // Thread үүссэн бүрт энэ хэсэг ажиллана
                for (int i = s; i < e; i++)
                    r->runTask(i, total);
                // Функц дуусмагц thread устна
            },
            runnable, start, end, num_total_tasks
        );
    }

    for (auto &t : threads)
        t.join();
}

TaskID TaskSystemParallelSpawn::runAsyncWithDeps(IRunnable *, int,
                                                 const std::vector<TaskID> &)
{
    // You do not need to implement this method.
    return 0;
}

void TaskSystemParallelSpawn::sync() 
{
    // You do not need to implement this method.
    return;
}

/*
 * ================================================================
 * Parallel Thread Pool Spinning Task System Implementation
 * ================================================================
 */

const char *TaskSystemParallelThreadPoolSpinning::name()
{
    return "Parallel + Thread Pool + Spin";
}

TaskSystemParallelThreadPoolSpinning::TaskSystemParallelThreadPoolSpinning(int num_threads)
    : ITaskSystem(num_threads)
{
    //
    // TODO: CSM306 student implementations may decide to perform setup
    // operations (such as thread pool construction) here.
    // Implementations are free to add new class member variables
    // (requiring changes to tasksys.h).
    //

    stop       = false;
    totalTasks = 0;
    nextTask   = 0;
    doneTasks  = 0;
    runnable   = nullptr;

    for (int i = 0; i < num_threads; i++)
    {
        workers.emplace_back([this]() {
            while (!stop)
            {
                int task = -1;
                {
                    std::lock_guard<std::mutex> lock(mtx);
                    if (nextTask < totalTasks)
                        task = nextTask++;
                }
                if (task != -1)
                {
                    runnable->runTask(task, totalTasks);
                    
                    std::lock_guard<std::mutex> lock(mtx);
                    doneTasks++;
                }
            }
        });
    }
}

TaskSystemParallelThreadPoolSpinning::~TaskSystemParallelThreadPoolSpinning()
{
    stop = true;
    for (auto &t : workers)
        t.join();
}

void TaskSystemParallelThreadPoolSpinning::run(IRunnable *r, int num_total_tasks)
{
    //
    // TODO: CSM306 students will modify the implementation of this
    // method in Part A.  The implementation provided below runs all
    // tasks sequentially on the calling thread.
    //

    {
        std::lock_guard<std::mutex> lock(mtx);
        runnable   = r;
        totalTasks = num_total_tasks;
        nextTask   = 0;
        doneTasks  = 0;
    }

    while (true)
    {
        std::lock_guard<std::mutex> lock(mtx);
        if (doneTasks >= totalTasks)
            break;
    }
}

TaskID TaskSystemParallelThreadPoolSpinning::runAsyncWithDeps(IRunnable *, int,
                                                              const std::vector<TaskID> &)
{
    // You do not need to implement this method.
    return 0;
}

void TaskSystemParallelThreadPoolSpinning::sync() 
{
    // You do not need to implement this method.
    return;
}

/*
 * ================================================================
 * Parallel Thread Pool Sleeping Task System Implementation
 * ================================================================
 */

const char *TaskSystemParallelThreadPoolSleeping::name()
{
    return "Parallel + Thread Pool + Sleep";
}

TaskSystemParallelThreadPoolSleeping::TaskSystemParallelThreadPoolSleeping(int num_threads)
    : ITaskSystem(num_threads)
{
    //
    // TODO: CSM306 student implementations may decide to perform setup
    // operations (such as thread pool construction) here.
    // Implementations are free to add new class member variables
    // (requiring changes to tasksys.h).
    //

    stop                = false;
    nextTaskID          = 0;
    totalRemainingTasks = 0;

    for (int i = 0; i < num_threads; i++)
        workers.emplace_back(&TaskSystemParallelThreadPoolSleeping::workerLoop, this);
}

TaskSystemParallelThreadPoolSleeping::~TaskSystemParallelThreadPoolSleeping()
{
    //
    // TODO: CSM306 student implementations may decide to perform cleanup
    // operations (such as thread pool shutdown construction) here.
    // Implementations are free to add new class member variables
    // (requiring changes to tasksys.h).
    //

    {
        std::lock_guard<std::mutex> lock(mtx);
        stop = true;
    }
    cv.notify_all();
    for (auto &t : workers)
        t.join();
}

void TaskSystemParallelThreadPoolSleeping::workerLoop()
{
    while (true)
    {
        std::unique_lock<std::mutex> lock(mtx);

        // Ажил ирэх эсвэл зогсоох хүртэл wait
        cv.wait(lock, [this]() {
            return stop || !readyQueue.empty();
        });

        if (stop) return;

        TaskID id      = readyQueue.front();
        BulkTask &task = tasks[id];
        int myTask     = task.nextTask++;

        if (task.nextTask >= task.numTasks)
            readyQueue.pop();

        lock.unlock();

        task.runnable->runTask(myTask, task.numTasks);

        lock.lock();
        task.finished++;

        if (task.finished == task.numTasks)
        {
            totalRemainingTasks--;

            for (TaskID childID : dependents[id])
            {
                auto it = tasks.find(childID);
                if (it != tasks.end())
                {
                    it->second.remainingDeps--;
                    if (it->second.remainingDeps == 0)
                    {
                        readyQueue.push(childID);
                        cv.notify_all();
                    }
                }
            }

            // Бүх ажил дуусвал sync()-ийг хүлээж буй master-ийг сэрээнэ
            if (totalRemainingTasks == 0)
                done_cv.notify_all();
        }
    }
}

void TaskSystemParallelThreadPoolSleeping::run(IRunnable *runnable, int num_total_tasks)
{
    //
    // TODO: CSM306 students will modify the implementation of this
    // method in Parts A and B.  The implementation provided below runs all
    // tasks sequentially on the calling thread.
    //

    runAsyncWithDeps(runnable, num_total_tasks, {});
    sync();
}

TaskID TaskSystemParallelThreadPoolSleeping::runAsyncWithDeps(IRunnable *runnable, int num_total_tasks,
                                                              const std::vector<TaskID> &deps)
{
    //
    // TODO: CSM306 students will implement this method in Part B.
    //

    std::unique_lock<std::mutex> lock(mtx);

    TaskID id = nextTaskID++;

    BulkTask task;
    task.id           = id;
    task.runnable     = runnable;
    task.numTasks     = num_total_tasks;
    task.nextTask     = 0;
    task.finished     = 0;
    task.deps         = deps;

    int realDeps = 0;
    for (TaskID dep : deps)
    {
        if (tasks.count(dep))
        {
            BulkTask &depTask = tasks[dep];
            if (depTask.finished < depTask.numTasks)
            {
                dependents[dep].push_back(id);
                realDeps++;
            }
        }
    }
    task.remainingDeps = realDeps;

    tasks[id] = task;
    totalRemainingTasks++;

    if (realDeps == 0)
    {
        readyQueue.push(id);
        cv.notify_all();
    }

    return id;
}

void TaskSystemParallelThreadPoolSleeping::sync()
{
    //
    // TODO: CSM306 students will modify the implementation of this method in Part B.
    //

    std::unique_lock<std::mutex> lock(mtx);
    done_cv.wait(lock, [this]() {
        return totalRemainingTasks == 0;
    });
}