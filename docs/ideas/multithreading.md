# Multithreading

This will impact the execution model. I want to add multithreading support to the language and runtime. This means a couple of things:

- A threadpool that is equal to the amount of cores minus the main thread must be standing by.
- Each thread on the threadpool has a runtime instance. They consume the same heap memory (so memory is shared). Stack and registers etc are per thread.
- In the language itself a method or function can be tagged with the @parallel attribute. That means that when calling that function, it will always be scheduled on the threadpool.
- bytecode for functions tagged with @parallel need to be replicated across thread runtimes.
- when a thread is not at work it must sleep until a job has been dispatched.
- I don't want this crammed into the existing runtime/execution design if it doesn't make sense. I rather have a redesign of the execution/runtime engine as a whole to reach a proper design.
- At the very least I want std::mutex synchronization primitive in lib/std/shade, backed by host functions where needed.
- Every @parallel function/method must always return a std::awaitable<T> for a returned value or an std::awaitable for functions/methods with no return type. This should have an await method that returns the value of the function once it is available. (once available it can be read as many times as needed). Also this happens transparantly. The developer doesn't have to explicitly return an std::awaitable. This is implicitly converted by the compiler on every @parallel function.
- every method/function with the @parallel attribute is awaitable through the await keyword, for example: await someparallelfunction(); This is syntactic sugar for calling .await() on the std::awaitable/std::awaitable<T>.
- using the await keyword a result can directly stored in a variable or field, for example: i32 result = await some_parallelfunction(); This is the same as std::awaitable<i32> a = some_parallelfunction(); i32 result = a.await();