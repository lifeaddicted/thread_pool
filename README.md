记录线程池的实现要点

常见的线程池由3个组件构成：
1. 任务队列
2. 状态&同步组件
3. Workers

线程池提供任务提交接口，将任务提交到任务队列中。
Workers则是执行WorkerLoop（从队列中取出任务执行的循环）的线程。
同步组件则是一个互斥量+条件变量
# 状态机
线程池可以看成一个状态机

Running--->Draining--->Stopped

- Running: 队列可接受新任务, worker正常取任务执行
- Draining: 队列不在接受新任务, worker从队列中取出所有任务执行后退出
- Stopped: 队列不接受新任务, 队列为空, 所有worker已退出

这个状态机可以使用两个状态变量来表示:

|stopping|accepting|状态|
|:-:|:-:|:-:|
|false|true|Running|
|true|false|Draining/Stopped|
# WorkerLoop
线程池中工作线程的核心是所执行的循环。
使用同步组件等待队列中有任务可用, 若被唤醒，则取出任务执行。

WorkerLoop的实现还是有几个值得注意的地方:
1. 条件变量的谓词（唤醒条件）
刚开始写条件变量的等待谓词，很容易绕晕。
但是记住谓词表示唤醒条件之后，就很清晰了。
比如在线程池的例子中，唤醒条件就是`线程池停止 || 队列非空`。
第一个条件控制关闭线程池时, worker能够不继续进入等待, 连续从队列中取出任务执行；第二个条件防止线程池运行期间的虚假唤醒
2. 优雅退出的实现
优雅退出的第一个点在1中已经说了，就是唤醒条件之一是线程池停止运行。第二个点是`停止 && 队列空`就退出循环
3. 临界区控制
临界区控制指的是作用域锁只用于队列的访问。不要将任务的执行也放进临界区中
```cpp
//workerLoop
for (;;) {

    Task task;

    {//3️⃣临界区控制
        std::unique_lock l(mu_);
        cv_.wait(l, [this]() {
            //1️⃣唤醒条件(条件1控制优雅退出, 条件2防止虚假唤醒)
            stopping_ || !taskQue_.Empty();
        });

        //2️⃣优雅退出(将剩余任务执行完)
        if (stopping && taskQue_.Empty())
            break;

        task = taskQue_.PopFront();
    }

    task();//执行任务
}
```
# 线程池关闭
线程池的关闭相对简单，主要需要注意三点：
1. 正确设置状态
2. 防止二次关闭
3. 线程join
4. 唤醒所有线程！！！⚠️老是忘
```cpp
//线程池关闭（阻塞）
void ShutDown() {
    {
        std::unique_lock l(mu_);
        if (!accepting && stopping) //2️⃣防止二次关闭
            return;

        accepting = false;  //1️⃣正确设置状态
        stopping = true;
    }

    cv_.notify_all();   //4️⃣唤醒所有线程⚠️

    for (auto& t : threads_) {  //3️⃣等待线程join（t是引用并不会拷贝）
        if (t.joinable())
            t.join();
    }
}
```
# 任务类型擦除
任务队列使用std::function<void()>将任务擦除为类型统一的可执行对象
## packaged_task
使用packaged_task可以通过future获取任务的执行结果。
通过lambda捕获packaged_task，将其转换为无参无返回的可调用对象。
即可放入到任务队列中
# 任务提交失败
任务提交失败应该使用状态码还是使用异常? 

这个问题的本质是：“任务提交失败”到底是“正常业务状态”还是“异常状态”?
线程池拒绝任务是正常的业务状态，不是异常情况，用返回值。
# 任务完成接续
Todo

接续（continuation/callback）。
如果只是简单的使用packaged_task + future，那么Submit接口的调用方只能通过future等待结果(在不引入其他机制的情况下)

换句话说，**future不擅长回调式/事件驱动式的结果处理**。解决这个问题，有几种方案：
1. 事件循环线程 + 完成队列。任务执行完后，将“结果”存入完成队列，事件循环线程从完成队列中取出结果执行接续任务
2. 提交任务时提交完成回调, 完成回调直接在任务完成时执行(也在worker中执行)
3. 封装带continuation的future。这是很多工程库的方向

可以提供3种接口：
- Post：fire and forget，只投递不关心结果
- Submit->future：异步执行，调用方主动取结果
- SubmitThen：任务完成后自动执行回调