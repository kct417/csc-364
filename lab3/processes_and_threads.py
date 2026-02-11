import time
import tempfile
import multiprocessing
from typing import Any, List, Tuple, Union
from queue import Queue as ThreadQueue
from threading import Thread
from multiprocessing import Process, Queue as ProcessQueue

def chunkify(data: list[int], num_chunks: int):
    size, remainder = divmod(len(data), num_chunks)
    chunks = []
    start = 0

    for i in range(num_chunks):
        extra = 1 if i < remainder else 0
        end = start + size + extra
        chunks.append(data[start:end])
        start = end

    return chunks

def sum_of_squares(seq: List[int]) -> int:
    sum = 0
    for num in seq:
        sum += num * num
    return sum

def cpu_worker(data: List[int], out_queue: Union[ThreadQueue, ProcessQueue]) -> None:
    result = sum_of_squares(data)
    out_queue.put(result)

def run_threads(data: List[int], num_threads: int) -> Tuple[int, float]:
    queue = ThreadQueue()
    chunks = chunkify(data, num_threads)
    threads = []
    start_time = time.perf_counter()
    for chunk in chunks:
        worker = Thread(target=cpu_worker, args=(chunk, queue))
        worker.start()
        threads.append(worker)
    total = 0
    for _ in threads:
        total += queue.get()
    for worker in threads:
        worker.join()
    end_time = time.perf_counter()
    return total, end_time - start_time

def run_processes(data: List[int], num_procs: int) -> Tuple[int, float]:
    queue = ProcessQueue()
    chunks = chunkify(data, num_procs)
    procs = []
    start_time = time.perf_counter()
    for chunk in chunks:
        worker = Process(target=cpu_worker, args=(chunk, queue))
        worker.start()
        procs.append(worker)
    total = 0
    for _ in procs:
        total += queue.get()
    for worker in procs:
        worker.join()
    end_time = time.perf_counter()
    return total, end_time - start_time

def io_worker(data: List[int]) -> None:
    with tempfile.TemporaryFile(mode="w+") as temp_file:
        try:
            temp_file.write(f"{data}\n")
            temp_file.flush()
        except Exception:
            pass

def run_threads_io(data: List[int], num_threads: int) -> Tuple[None, float]:
    chunks = chunkify(data, num_threads)
    threads = []
    start_time = time.perf_counter()
    for chunk in chunks:
        worker = Thread(target=io_worker, args=(chunk,))
        worker.start()
        threads.append(worker)
    for worker in threads:
        worker.join()
    end_time = time.perf_counter()
    return None, end_time - start_time

def run_processes_io(data: List[int], num_procs: int) -> Tuple[None, float]:
    chunks = chunkify(data, num_procs)
    procs = []
    start_time = time.perf_counter()
    for chunk in chunks:
        worker = Process(target=io_worker, args=(chunk,))
        worker.start()
        procs.append(worker)
    for worker in procs:
        worker.join()
    end_time = time.perf_counter()
    return None, end_time - start_time

def average_time(func: Any, *args: Any, trials: int) -> Tuple[Union[int, None], float, List[float]]:
    times = []
    result_val = None
    for _ in range(trials):
        result_val, time = func(*args)
        times.append(time)
    avg = sum(times) / len(times)
    return result_val, avg, times

def run_trials(num_elements: int = 50_000_000, num_workers: int = 4, trials: int = 3) -> None:
    data = list(range(num_elements))

    print(f"\n=== Processes and Threads: {num_elements} elements, {num_workers} workers, {trials} trials ===")

    print("\n=== Running Trials ===")

    res_t_cpu, avg_time_thread_cpu, times_thread_cpu = average_time(run_threads, data, num_workers, trials=trials)
    res_p_cpu, avg_time_proc_cpu, times_proc_cpu = average_time(run_processes, data, num_workers, trials=trials)
    res_t_io, avg_time_thread_io, times_thread_io = average_time(run_threads_io, data, num_workers, trials=trials)
    res_p_io, avg_time_proc_io, times_proc_io = average_time(run_processes_io, data, num_workers, trials=trials)

    print("\n=== CPU bound ===")
    print(f" Threads: res {res_t_cpu}, avg time {avg_time_thread_cpu:.4f}s (trial times: {times_thread_cpu})")
    print(f" Processes: res {res_p_cpu}, avg time {avg_time_proc_cpu:.4f}s (trial times: {times_proc_cpu})")

    print("\n=== I/O bound ===")
    print(f" Threads (I/O): res {res_t_io}, avg time {avg_time_thread_io:.4f}s (trial times: {times_thread_io})")
    print(f" Processes (I/O): res {res_p_io}, avg time {avg_time_proc_io:.4f}s (trial times: {times_proc_io})")

    summary = {
        "threads_cpu_avg": avg_time_thread_cpu,
        "processes_cpu_avg": avg_time_proc_cpu,
        "threads_io_avg": avg_time_thread_io,
        "processes_io_avg": avg_time_proc_io
    }

    print("\n=== Summary ===")
    for key, value in summary.items():
        print(f" {key}: {value:.4f}")

def main() -> None:
    try:
        multiprocessing.set_start_method("spawn")
    except RuntimeError:
        pass

    run_trials()

if __name__ == "__main__":
    main()
