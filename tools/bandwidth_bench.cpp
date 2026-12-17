// STREAM 风格纯内存带宽微基准（copy / scale / add / triad）。
// 用途：实测本机内存带宽（GB/s），与 SpMV/CSR 的“最小流量估算”对照，替代报告中
//       未经独立测量的经验参考值。自包含，不依赖 csr 模块。
// 流量口径（STREAM 惯例，double=8B）：copy/scale 每元素 2 次传输 = 16B；add/triad 3 次 = 24B。
// 编译：见 scripts/run_bandwidth.ps1（在 ASCII 临时目录编译，规避 MinGW ld 中文路径编码问题）。
#include <algorithm>
#include <chrono>
#include <cmath>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <numeric>
#include <string>
#include <vector>
#include <omp.h>

static double mean_of(const std::vector<double>& v) {
    return std::accumulate(v.begin(), v.end(), 0.0) / static_cast<double>(v.size());
}
static double stddev_of(const std::vector<double>& v, double m) {
    double s = 0.0;
    for (double x : v) s += (x - m) * (x - m);
    return std::sqrt(s / static_cast<double>(v.size()));
}

int main(int argc, char** argv) {
    long long n = 1LL << 25;          // 33,554,432 元素 × 8B = 256MB/数组；3 数组约 768MB，远超 L3
    int repeat = 20, warmup = 5, threads = omp_get_max_threads();
    std::string out = "results/bandwidth.csv", name = "stream_like";

    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "--n") n = std::stoll(argv[++i]);
        else if (a == "--repeat") repeat = std::stoi(argv[++i]);
        else if (a == "--warmup") warmup = std::stoi(argv[++i]);
        else if (a == "--threads") threads = std::stoi(argv[++i]);
        else if (a == "--out") out = argv[++i];
        else if (a == "--name") name = argv[++i];
        else { std::cerr << "unknown argument: " << a << "\n"; return 2; }
    }
    omp_set_num_threads(threads);

    std::vector<double> a(n), b(n), c(n);
    #pragma omp parallel for num_threads(threads) schedule(static)
    for (long long i = 0; i < n; ++i) { a[i] = 1.0; b[i] = 2.0; c[i] = 0.0; }

    auto run_kernel = [&](const char* kname, double bytes_per_elem, auto&& fn) {
        for (int w = 0; w < warmup; ++w) fn();

        std::vector<double> times;
        times.reserve(repeat);
        for (int r = 0; r < repeat; ++r) {
            auto t0 = std::chrono::steady_clock::now();
            fn();
            auto t1 = std::chrono::steady_clock::now();
            times.push_back(std::chrono::duration<double, std::milli>(t1 - t0).count());
        }
        double mean_ms = mean_of(times);
        double min_ms = *std::min_element(times.begin(), times.end());
        double max_ms = *std::max_element(times.begin(), times.end());
        double std_ms = stddev_of(times, mean_ms);

        double bytes = static_cast<double>(n) * bytes_per_elem;
        double mean_gbs = bytes / (mean_ms / 1000.0) / 1e9;
        double peak_gbs = bytes / (min_ms / 1000.0) / 1e9;

        // 校验和：汇总三个数组，防止 -O3 把写数组的内核当作死代码消除（不计时）。
        double checksum = 0.0;
        #pragma omp parallel for num_threads(threads) reduction(+:checksum) schedule(static)
        for (long long i = 0; i < n; ++i) checksum += a[i] + b[i] + c[i];

        std::cout << std::fixed << std::setprecision(4)
                  << "[" << kname << "] t=" << threads << " mean=" << mean_ms
                  << "ms min=" << min_ms << " meanBW=" << mean_gbs
                  << " peakBW=" << peak_gbs << " GB/s checksum=" << checksum << "\n";

        std::filesystem::path out_path(out);
        if (!out_path.parent_path().empty())
            std::filesystem::create_directories(out_path.parent_path());
        bool new_file = !std::filesystem::exists(out);
        std::ofstream fout(out, std::ios::app);
        if (!fout) { std::cerr << "cannot write " << out << "\n"; std::exit(1); }
        if (new_file) {
            fout << "timestamp,name,threads,n,kernel,repeat,warmup,mean_ms,min_ms,max_ms,"
                    "std_ms,mean_gbs,peak_gbs,bytes_per_elem,checksum\n";
        }
        std::time_t now = std::time(nullptr);
        char tbuf[32];
        std::strftime(tbuf, sizeof(tbuf), "%Y-%m-%d %H:%M:%S", std::localtime(&now));
        fout << tbuf << "," << name << "," << threads << "," << n << "," << kname << ","
             << repeat << "," << warmup << "," << mean_ms << "," << min_ms << "," << max_ms << ","
             << std_ms << "," << mean_gbs << "," << peak_gbs << "," << bytes_per_elem << ","
             << checksum << "\n";
    };

    std::cout << "=== STREAM-like bandwidth: n=" << n << " (" << (n * 8 / 1024 / 1024)
              << " MB/array), repeat=" << repeat << " warmup=" << warmup << " threads=" << threads
              << " ===\n";

    run_kernel("copy",  16.0, [&]() {
        #pragma omp parallel for num_threads(threads) schedule(static)
        for (long long i = 0; i < n; ++i) c[i] = a[i];
    });
    run_kernel("scale", 16.0, [&]() {
        #pragma omp parallel for num_threads(threads) schedule(static)
        for (long long i = 0; i < n; ++i) b[i] = 2.0 * c[i];
    });
    run_kernel("add",   24.0, [&]() {
        #pragma omp parallel for num_threads(threads) schedule(static)
        for (long long i = 0; i < n; ++i) c[i] = a[i] + b[i];
    });
    run_kernel("triad", 24.0, [&]() {
        #pragma omp parallel for num_threads(threads) schedule(static)
        for (long long i = 0; i < n; ++i) c[i] = a[i] + 2.0 * b[i];
    });

    std::cout << "CSV appended: " << out << "\n";
    return 0;
}
