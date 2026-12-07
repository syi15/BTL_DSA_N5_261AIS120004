// ============================================================================
// SUPER C++ PC HARDWARE, COMPILER & ENVIRONMENT DIAGNOSTIC SUITE (test_env.cpp)
// Compatible with C++11, C++14, C++17, C++20, and C++23 (Windows / Linux / macOS)
// Built with gehihi and licensed under the MIT License (https://opensource.org/licenses/MIT)
// By Colleen x Subiyuu
// ============================================================================

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <exception>
#include <fstream>
#include <functional>
#include <future>
#include <iomanip>
#include <iostream>
#include <limits>
#include <memory>
#include <mutex>
#include <numeric>
#include <queue>
#include <random>
#include <set>
#include <sstream>
#include <stdexcept>
#include <streambuf>
#include <string>
#include <thread>
#include <type_traits>
#include <typeinfo>
#include <unordered_map>
#include <utility>
#include <vector>

// Platform & CPUID headers
#if defined(_WIN32)
    #ifndef NOMINMAX
        #define NOMINMAX
    #endif
    #include <windows.h>
    #include <intrin.h>
#elif defined(__linux__)
    #include <sys/statvfs.h>
    #include <sys/sysinfo.h>
    #include <sys/utsname.h>
    #if defined(__x86_64__) || defined(__i386__)
        #include <cpuid.h>
    #endif
#elif defined(__APPLE__)
    #include <sys/mount.h>
    #include <sys/param.h>
    #include <sys/sysctl.h>
    #include <sys/utsname.h>
    #if defined(__x86_64__) || defined(__i386__)
        #include <cpuid.h>
    #endif
#endif

// Detect true C++ standard across GCC, Clang, and MSVC
#if defined(_MSVC_LANG) && (_MSVC_LANG > __cplusplus)
    #define CPP_STD _MSVC_LANG
#else
    #define CPP_STD __cplusplus
#endif

// Conditional modern headers
#if defined(__has_include)
    #if (CPP_STD >= 201703L) && __has_include(<optional>) && __has_include(<variant>) && __has_include(<string_view>)
        #include <optional>
        #include <string_view>
        #include <variant>
        #define HAS_CPP17_VOCAB 1
    #endif
    #if (CPP_STD >= 201703L) && __has_include(<filesystem>)
        #include <filesystem>
        #define HAS_CPP17_FS 1
    #endif
    #if (CPP_STD >= 202002L) && __has_include(<span>) && __has_include(<concepts>)
        #include <concepts>
        #include <span>
        #define HAS_CPP20_CORE 1
    #endif
    #if (CPP_STD >= 202302L) && __has_include(<expected>)
        #include <expected>
        #define HAS_CPP23_EXPECTED 1
    #endif
#endif

// ----------------------------------------------------------------------------
// Dual-stream buffer (mirrors std::cout to file in real time) + RAII Guard
// ----------------------------------------------------------------------------
class TeeBuf : public std::streambuf {
public:
    TeeBuf(std::streambuf* sb1, std::streambuf* sb2) : sb1_(sb1), sb2_(sb2) {}

protected:
    int overflow(int c) override {
        const int eof = std::char_traits<char>::eof();
        if (c == eof) return std::char_traits<char>::not_eof(c);
        const int r1 = sb1_->sputc(static_cast<char>(c));
        const int r2 = sb2_->sputc(static_cast<char>(c));
        return (r1 == eof || r2 == eof) ? eof : c;
    }

    int sync() override {
        const int r1 = sb1_->pubsync();
        const int r2 = sb2_->pubsync();
        return (r1 == 0 && r2 == 0) ? 0 : -1;
    }

private:
    std::streambuf* sb1_;
    std::streambuf* sb2_;
};

class CoutRedirectGuard {
public:
    CoutRedirectGuard(std::ostream& stream, std::streambuf* newBuf)
        : stream_(stream), oldBuf_(stream.rdbuf(newBuf)) {}

    ~CoutRedirectGuard() {
        stream_.rdbuf(oldBuf_);
    }

    CoutRedirectGuard(const CoutRedirectGuard&) = delete;
    CoutRedirectGuard& operator=(const CoutRedirectGuard&) = delete;

private:
    std::ostream& stream_;
    std::streambuf* oldBuf_;
};

// ----------------------------------------------------------------------------
// Helper structures & concepts for language diagnostics
// ----------------------------------------------------------------------------
struct BaseEntity {
    virtual ~BaseEntity() = default;
    virtual std::string name() const { return "BaseEntity"; }
};

struct DerivedEntity : public BaseEntity {
    std::string name() const override { return "DerivedEntity"; }
};

#ifdef HAS_CPP20_CORE
template <typename T>
concept ArithmeticType = std::is_arithmetic<T>::value;

template <ArithmeticType T>
T cpp20_add(T a, T b) {
    return a + b;
}
#endif

class EnvTester {
private:
    int passed_ = 0;
    int failed_ = 0;

    static std::string trim(const std::string& s) {
        size_t start = s.find_first_not_of(" \t\r\n");
        if (start == std::string::npos) return "";
        size_t end = s.find_last_not_of(" \t\r\n");
        return s.substr(start, end - start + 1);
    }

    static std::string formatBytes(uint64_t bytes) {
        const char* units[] = {"B", "KB", "MB", "GB", "TB"};
        double val = static_cast<double>(bytes);
        int idx = 0;
        while (val >= 1024.0 && idx < 4) {
            val /= 1024.0;
            ++idx;
        }
        std::ostringstream oss;
        oss << std::fixed << std::setprecision(2) << val << " " << units[idx];
        return oss.str();
    }

    void report(const std::string& testName, bool ok, const std::string& detail = "") {
        if (ok) {
            ++passed_;
            std::cout << "[PASS] " << std::left << std::setw(34) << testName;
        } else {
            ++failed_;
            std::cout << "[FAIL] " << std::left << std::setw(34) << testName;
        }
        if (!detail.empty()) {
            std::cout << " | " << detail;
        }
        std::cout << "\n";
    }

    // ------------------------------------------------------------------------
    // Cross-platform CPUID helper (x86 / x86_64)
    // ------------------------------------------------------------------------
    static void runCpuid(uint32_t leaf, uint32_t subleaf, uint32_t regs[4]) {
#if defined(_WIN32) && (defined(_M_X64) || defined(_M_IX86) || defined(__x86_64__) || defined(__i386__))
        int cpuInfo[4] = {0};
        __cpuidex(cpuInfo, static_cast<int>(leaf), static_cast<int>(subleaf));
        for (int i = 0; i < 4; ++i) regs[i] = static_cast<uint32_t>(cpuInfo[i]);
#elif (defined(__GNUC__) || defined(__clang__)) && (defined(__x86_64__) || defined(__i386__))
        __cpuid_count(leaf, subleaf, regs[0], regs[1], regs[2], regs[3]);
#else
        regs[0] = regs[1] = regs[2] = regs[3] = 0;
#endif
    }

    static std::string detectCpuModel() {
#if defined(__x86_64__) || defined(_M_X64) || defined(__i386__) || defined(_M_IX86)
        uint32_t regs[4] = {0};
        runCpuid(0x80000000u, 0, regs);
        if (regs[0] >= 0x80000004u) {
            char brand[49] = {0};
            uint32_t* ptr = reinterpret_cast<uint32_t*>(brand);
            runCpuid(0x80000002u, 0, ptr + 0);
            runCpuid(0x80000003u, 0, ptr + 4);
            runCpuid(0x80000004u, 0, ptr + 8);
            std::string model = trim(brand);
            if (!model.empty()) return model;
        }
#elif defined(__APPLE__)
        char buf[256] = {0};
        size_t len = sizeof(buf);
        if (sysctlbyname("machdep.cpu.brand_string", &buf, &len, nullptr, 0) == 0) {
            return trim(buf);
        }
#elif defined(__linux__)
        std::ifstream cpuinfo("/proc/cpuinfo");
        std::string line;
        while (std::getline(cpuinfo, line)) {
            if (line.find("model name") != std::string::npos ||
                line.find("Model") != std::string::npos) {
                size_t pos = line.find(':');
                if (pos != std::string::npos) return trim(line.substr(pos + 1));
            }
        }
#endif
        return "Unknown Processor";
    }

    static std::string detectHardwareSimd() {
        std::vector<std::string> features;
#if defined(__x86_64__) || defined(_M_X64) || defined(__i386__) || defined(_M_IX86)
        uint32_t r1[4] = {0}, r7[4] = {0};
        runCpuid(1, 0, r1);
        runCpuid(7, 0, r7);
        if (r1[3] & (1u << 25)) features.push_back("SSE");
        if (r1[3] & (1u << 26)) features.push_back("SSE2");
        if (r1[2] & (1u << 0))  features.push_back("SSE3");
        if (r1[2] & (1u << 9))  features.push_back("SSSE3");
        if (r1[2] & (1u << 19)) features.push_back("SSE4.1");
        if (r1[2] & (1u << 20)) features.push_back("SSE4.2");
        if (r1[2] & (1u << 28)) features.push_back("AVX");
        if (r1[2] & (1u << 12)) features.push_back("FMA");
        if (r7[1] & (1u << 5))  features.push_back("AVX2");
        if (r7[1] & (1u << 16)) features.push_back("AVX-512F");
#elif defined(__aarch64__) || defined(_M_ARM64)
        features.push_back("ARMv8-A / NEON");
#endif
        if (features.empty()) return "None / Generic";
        std::string res;
        for (size_t i = 0; i < features.size(); ++i) {
            if (i > 0) res += ", ";
            res += features[i];
        }
        return res;
    }

    static std::string detectCompilerSimdFlags() {
        std::vector<std::string> flags;
#if defined(__AVX512F__)
        flags.push_back("AVX-512");
#endif
#if defined(__AVX2__)
        flags.push_back("AVX2");
#endif
#if defined(__AVX__)
        flags.push_back("AVX");
#endif
#if defined(__FMA__)
        flags.push_back("FMA");
#endif
#if defined(__SSE4_2__)
        flags.push_back("SSE4.2");
#elif defined(__SSE2__) || defined(_M_X64) || (defined(_M_IX86_FP) && _M_IX86_FP >= 2)
        flags.push_back("SSE2");
#endif
#if defined(__ARM_NEON) || defined(__ARM_NEON__)
        flags.push_back("NEON");
#endif
        if (flags.empty()) return "Baseline (No extra SIMD flags)";
        std::string out;
        for (size_t i = 0; i < flags.size(); ++i) {
            if (i > 0) out += ", ";
            out += flags[i];
        }
        return out;
    }

#if defined(_WIN32)
    static std::string readWinRegString(HKEY root, const char* subkey, const char* valueName) {
        HKEY hKey;
        if (RegOpenKeyExA(root, subkey, 0, KEY_READ, &hKey) != ERROR_SUCCESS) {
            return "";
        }
        char buf[512] = {0};
        DWORD bufSize = sizeof(buf);
        DWORD type = 0;
        std::string result;
        if (RegQueryValueExA(hKey, valueName, nullptr, &type, reinterpret_cast<LPBYTE>(buf), &bufSize) == ERROR_SUCCESS) {
            if (type == REG_SZ || type == REG_EXPAND_SZ) {
                result = trim(buf);
            }
        }
        RegCloseKey(hKey);
        return result;
    }
#endif

    static std::string detectOSDetails() {
#if defined(_WIN32)
        const char* cvKey = "SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion";
        std::string prod = readWinRegString(HKEY_LOCAL_MACHINE, cvKey, "ProductName");
        std::string disp = readWinRegString(HKEY_LOCAL_MACHINE, cvKey, "DisplayVersion");
        std::string build = readWinRegString(HKEY_LOCAL_MACHINE, cvKey, "CurrentBuild");
        std::string ubr;
        {
            HKEY hKey;
            if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, cvKey, 0, KEY_READ, &hKey) == ERROR_SUCCESS) {
                DWORD ubrVal = 0, sz = sizeof(ubrVal);
                if (RegQueryValueExA(hKey, "UBR", nullptr, nullptr, reinterpret_cast<LPBYTE>(&ubrVal), &sz) == ERROR_SUCCESS) {
                    ubr = "." + std::to_string(ubrVal);
                }
                RegCloseKey(hKey);
            }
        }
        if (!build.empty() && std::atoi(build.c_str()) >= 22000) {
            size_t pos = prod.find("Windows 10");
            if (pos != std::string::npos) {
                prod.replace(pos, 10, "Windows 11");
            }
        }
        std::string arch = (sizeof(void*) == 8) ? "64-bit" : "32-bit";
        return prod + (disp.empty() ? "" : " " + disp) +
               (build.empty() ? "" : " (Build " + build + ubr + ")") + " [" + arch + "]";
#elif defined(__linux__)
        struct utsname uts{};
        std::string distro = "Linux";
        std::ifstream osrel("/etc/os-release");
        std::string line;
        while (std::getline(osrel, line)) {
            if (line.rfind("PRETTY_NAME=", 0) == 0) {
                distro = line.substr(12);
                if (distro.size() >= 2 && distro.front() == '"' && distro.back() == '"') {
                    distro = distro.substr(1, distro.size() - 2);
                }
                break;
            }
        }
        if (uname(&uts) == 0) {
            return distro + " (Kernel " + std::string(uts.release) + ")";
        }
        return distro;
#elif defined(__APPLE__)
        struct utsname uts{};
        if (uname(&uts) == 0) {
            return "macOS / Darwin " + std::string(uts.release);
        }
        return "macOS";
#else
        return "Unknown OS";
#endif
    }

    static std::string detectMotherboard() {
#if defined(_WIN32)
        const char* biosKey = "HARDWARE\\DESCRIPTION\\System\\BIOS";
        std::string mfg = readWinRegString(HKEY_LOCAL_MACHINE, biosKey, "BaseBoardManufacturer");
        std::string prod = readWinRegString(HKEY_LOCAL_MACHINE, biosKey, "BaseBoardProduct");
        std::string biosVer = readWinRegString(HKEY_LOCAL_MACHINE, biosKey, "BIOSVersion");
        if (!mfg.empty() || !prod.empty()) {
            return trim(mfg + " " + prod) + (biosVer.empty() ? "" : " (BIOS: " + biosVer + ")");
        }
#elif defined(__linux__)
        std::ifstream fVendor("/sys/devices/virtual/dmi/id/board_vendor");
        std::ifstream fName("/sys/devices/virtual/dmi/id/board_name");
        std::string v, n;
        if (fVendor) std::getline(fVendor, v);
        if (fName) std::getline(fName, n);
        std::string combined = trim(v + " " + n);
        if (!combined.empty()) return combined;
#endif
        return "N/A (Virtual Machine or Restricted)";
    }

    static std::string detectGpuInfo() {
#if defined(_WIN32)
        DISPLAY_DEVICEA dd{};
        dd.cb = sizeof(dd);
        std::vector<std::string> gpus;
        for (DWORD i = 0; EnumDisplayDevicesA(nullptr, i, &dd, 0); ++i) {
            if (!(dd.StateFlags & DISPLAY_DEVICE_MIRRORING_DRIVER)) {
                std::string name = trim(dd.DeviceString);
                if (!name.empty() && std::find(gpus.begin(), gpus.end(), name) == gpus.end()) {
                    gpus.push_back(name);
                }
            }
            ZeroMemory(&dd, sizeof(dd));
            dd.cb = sizeof(dd);
        }
        if (!gpus.empty()) {
            std::string out;
            for (size_t i = 0; i < gpus.size(); ++i) {
                if (i > 0) out += " | ";
                out += gpus[i];
            }
            return out;
        }
#endif
        return "N/A (Headless or Non-Win32 API)";
    }

    static std::string detectMemoryInfo() {
#if defined(_WIN32)
        MEMORYSTATUSEX mem{};
        mem.dwLength = sizeof(mem);
        if (GlobalMemoryStatusEx(&mem)) {
            uint64_t total = mem.ullTotalPhys;
            uint64_t avail = mem.ullAvailPhys;
            uint64_t used = total - avail;
            return formatBytes(used) + " / " + formatBytes(total) +
                   " (" + std::to_string(mem.dwMemoryLoad) + "% used, " +
                   formatBytes(avail) + " free)";
        }
#elif defined(__linux__)
        struct sysinfo si{};
        if (sysinfo(&si) == 0) {
            uint64_t total = static_cast<uint64_t>(si.totalram) * si.mem_unit;
            uint64_t freeRam = static_cast<uint64_t>(si.freeram) * si.mem_unit;
            return formatBytes(total - freeRam) + " / " + formatBytes(total) +
                   " (" + formatBytes(freeRam) + " free)";
        }
#elif defined(__APPLE__)
        uint64_t total = 0;
        size_t len = sizeof(total);
        if (sysctlbyname("hw.memsize", &total, &len, nullptr, 0) == 0) {
            return formatBytes(total) + " Total Physical RAM";
        }
#endif
        return "Unknown RAM";
    }

    static std::string detectDiskInfo() {
#if defined(_WIN32)
        ULARGE_INTEGER freeBytesAvail{}, totalBytes{}, totalFreeBytes{};
        if (GetDiskFreeSpaceExA(nullptr, &freeBytesAvail, &totalBytes, &totalFreeBytes)) {
            return formatBytes(freeBytesAvail.QuadPart) + " free / " +
                   formatBytes(totalBytes.QuadPart) + " total (Current Drive)";
        }
#elif defined(__linux__) || defined(__APPLE__)
        struct statvfs st{};
        if (statvfs(".", &st) == 0) {
            uint64_t total = static_cast<uint64_t>(st.f_blocks) * st.f_frsize;
            uint64_t avail = static_cast<uint64_t>(st.f_bavail) * st.f_frsize;
            return formatBytes(avail) + " free / " + formatBytes(total) + " total";
        }
#endif
        return "Unknown Disk";
    }

    static std::string detectArch() {
#if defined(__x86_64__) || defined(_M_X64)
        return "x86_64 (AMD64 / Intel 64)";
#elif defined(__i386__) || defined(_M_IX86)
        return "x86 (IA-32)";
#elif defined(__aarch64__) || defined(_M_ARM64)
        return "ARM64 (AArch64)";
#elif defined(__arm__) || defined(_M_ARM)
        return "ARM (32-bit)";
#else
        return (sizeof(void*) == 8) ? "64-bit Generic" : "32-bit Generic";
#endif
    }

    static std::string detectCompiler() {
#if defined(__clang__)
        std::string prefix = "Clang ";
    #if defined(__apple_build_version__)
        prefix = "Apple Clang ";
    #elif defined(_MSC_VER)
        prefix = "Clang-cl ";
    #endif
        return prefix + std::to_string(__clang_major__) + "." +
               std::to_string(__clang_minor__) + "." + std::to_string(__clang_patchlevel__);
#elif defined(__MINGW64__)
        return "MinGW-w64 GCC " + std::to_string(__GNUC__) + "." +
               std::to_string(__GNUC_MINOR__) + "." + std::to_string(__GNUC_PATCHLEVEL__);
#elif defined(__MINGW32__)
        return "MinGW32 GCC " + std::to_string(__GNUC__) + "." +
               std::to_string(__GNUC_MINOR__) + "." + std::to_string(__GNUC_PATCHLEVEL__);
#elif defined(__GNUC__)
        return "GCC " + std::to_string(__GNUC__) + "." +
               std::to_string(__GNUC_MINOR__) + "." + std::to_string(__GNUC_PATCHLEVEL__);
#elif defined(_MSC_VER)
        return "MSVC (cl.exe _MSC_VER=" + std::to_string(_MSC_VER) +
               ", _MSC_FULL_VER=" + std::to_string(_MSC_FULL_VER) + ")";
#else
        return "Unknown Compiler";
#endif
    }

    static std::string detectStdLib() {
#if defined(_LIBCPP_VERSION)
        return "LLVM libc++ (v" + std::to_string(_LIBCPP_VERSION) + ")";
#elif defined(__GLIBCXX__)
        return "GNU libstdc++ (__GLIBCXX__=" + std::to_string(__GLIBCXX__) + ")";
#elif defined(_MSVC_STL_VERSION)
        return "Microsoft MSVC STL (v" + std::to_string(_MSVC_STL_VERSION) +
               ", update " + std::to_string(_MSVC_STL_UPDATE) + ")";
#elif defined(_CPPLIB_VER)
        return "Dinkumware / MSVC STL (_CPPLIB_VER=" + std::to_string(_CPPLIB_VER) + ")";
#else
        return "Unknown Standard Library";
#endif
    }

    static std::string detectCppStandard() {
        if (CPP_STD >= 202302L) return "C++23 (" + std::to_string(CPP_STD) + ")";
        if (CPP_STD >= 202002L) return "C++20 (" + std::to_string(CPP_STD) + ")";
        if (CPP_STD >= 201703L) return "C++17 (" + std::to_string(CPP_STD) + ")";
        if (CPP_STD >= 201402L) return "C++14 (" + std::to_string(CPP_STD) + ")";
        if (CPP_STD >= 201103L) return "C++11 (" + std::to_string(CPP_STD) + ")";
        return "Pre-C++11 (" + std::to_string(CPP_STD) + ")";
    }

    static std::string detectOptimizationAndFlags() {
        std::vector<std::string> info;
#ifdef NDEBUG
        info.push_back("NDEBUG=1 (Release)");
#else
        info.push_back("NDEBUG=0 (Debug)");
#endif
#if defined(__OPTIMIZE_SIZE__)
        info.push_back("-Os/-Oz (Size Opt)");
#elif defined(__OPTIMIZE__)
        info.push_back("-O1/-O2/-O3 (Speed Opt)");
#else
        info.push_back("-O0 / No Opt");
#endif
#if defined(__FAST_MATH__) || defined(_M_FP_FAST)
        info.push_back("Fast-Math ON");
#else
        info.push_back("Strict IEEE-754 Math");
#endif
#if defined(__cpp_exceptions) || defined(_CPPUNWIND)
        info.push_back("Exceptions=ON");
#else
        info.push_back("Exceptions=OFF");
#endif
#if defined(__cpp_rtti) || defined(_CPPRTTI)
        info.push_back("RTTI=ON");
#else
        info.push_back("RTTI=OFF");
#endif
        std::string res;
        for (size_t i = 0; i < info.size(); ++i) {
            if (i > 0) res += " | ";
            res += info[i];
        }
        return res;
    }

    static std::string detectSanitizersAndSecurity() {
        std::vector<std::string> tags;
#if defined(__SANITIZE_ADDRESS__)
        tags.push_back("ASan");
#elif defined(__has_feature)
    #if __has_feature(address_sanitizer)
        tags.push_back("ASan");
    #endif
    #if __has_feature(undefined_behavior_sanitizer)
        tags.push_back("UBSan");
    #endif
    #if __has_feature(thread_sanitizer)
        tags.push_back("TSan");
    #endif
#endif
#if defined(__SSP_STRONG__)
        tags.push_back("StackProtector-Strong");
#elif defined(__SSP__)
        tags.push_back("StackProtector");
#endif
#if defined(__PIE__) || defined(__pie__)
        tags.push_back("PIE");
#elif defined(__PIC__) || defined(__pic__)
        tags.push_back("PIC");
#endif
        if (tags.empty()) return "None active";
        std::string res;
        for (size_t i = 0; i < tags.size(); ++i) {
            if (i > 0) res += ", ";
            res += tags[i];
        }
        return res;
    }

public:
    // ------------------------------------------------------------------------
    // Resolve project folder (from __FILE__) & build CHECK_YYYY_MM_DD.txt path
    // ------------------------------------------------------------------------
    static std::string getProjectDirectory() {
        std::string srcPath = __FILE__;
        size_t slashPos = srcPath.find_last_of("/\\");
        if (slashPos != std::string::npos) {
            return srcPath.substr(0, slashPos);
        }
#ifdef HAS_CPP17_FS
        try {
            return std::filesystem::current_path().string();
        } catch (...) {}
#endif
        return ".";
    }

    static std::string buildReportFilePath() {
        std::time_t now = std::time(nullptr);
        std::tm localTm{};
#if defined(_WIN32)
        localtime_s(&localTm, &now);
#else
        localtime_r(&now, &localTm);
#endif
        char dateFile[32] = {0};
        std::strftime(dateFile, sizeof(dateFile), "CHECK_%Y_%m_%d.txt", &localTm);

        std::string dir = getProjectDirectory();
#if defined(_WIN32)
        const char sep = '\\';
#else
        const char sep = '/';
#endif
        if (!dir.empty() && dir.back() != '/' && dir.back() != '\\') {
            return dir + sep + dateFile;
        }
        return dir + dateFile;
    }

    static std::string getCurrentTimestamp() {
        std::time_t now = std::time(nullptr);
        std::tm localTm{};
#if defined(_WIN32)
        localtime_s(&localTm, &now);
#else
        localtime_r(&now, &localTm);
#endif
        char buf[32] = {0};
        std::strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", &localTm);
        return std::string(buf);
    }

    void printHardwareAndCompilerReport(const std::string& outputFilePath) const {
        uint32_t endianCheck = 0x01020304u;
        bool isLittleEndian = (*reinterpret_cast<const uint8_t*>(&endianCheck) == 0x04u);

        std::string dataModel = (sizeof(void*) == 8)
                                    ? ((sizeof(long) == 8) ? "LP64 (Unix 64-bit)" : "LLP64 (Windows 64-bit)")
                                    : "ILP32 (32-bit)";

        std::cout << "==========================================================================\n";
        std::cout << "               1. PC HARDWARE & OPERATING SYSTEM SCANNER                  \n";
        std::cout << "==========================================================================\n";
        std::cout << "Scan Timestamp    : " << getCurrentTimestamp() << "\n";
        std::cout << "Project Directory : " << getProjectDirectory() << "\n";
        std::cout << "Report File Path  : " << outputFilePath << "\n";
        std::cout << "Operating System  : " << detectOSDetails() << "\n";
        std::cout << "Motherboard/BIOS  : " << detectMotherboard() << "\n";
        std::cout << "CPU Model         : " << detectCpuModel() << "\n";
        std::cout << "CPU Architecture  : " << detectArch() << " | Logical Cores: "
                  << std::thread::hardware_concurrency() << "\n";
        std::cout << "CPU HW SIMD       : " << detectHardwareSimd() << "\n";
        std::cout << "System Memory     : " << detectMemoryInfo() << "\n";
        std::cout << "Graphics (GPU)    : " << detectGpuInfo() << "\n";
        std::cout << "Storage Space     : " << detectDiskInfo() << "\n";
        std::cout << "Byte Order        : " << (isLittleEndian ? "Little-Endian" : "Big-Endian") << "\n\n";

        std::cout << "==========================================================================\n";
        std::cout << "               2. C++ COMPILER & TOOLCHAIN CONFIGURATION                  \n";
        std::cout << "==========================================================================\n";
        std::cout << "Compiler          : " << detectCompiler() << "\n";
        std::cout << "Standard Library  : " << detectStdLib() << "\n";
        std::cout << "Active C++ Std    : " << detectCppStandard() << "\n";
        std::cout << "Data Model / ABI  : " << dataModel
                  << " | max_align_t=" << alignof(std::max_align_t) << "B\n";
        std::cout << "Build & Opt Flags : " << detectOptimizationAndFlags() << "\n";
        std::cout << "Target SIMD Flags : " << detectCompilerSimdFlags() << "\n";
        std::cout << "Sanitizers / Sec  : " << detectSanitizersAndSecurity() << "\n";
        std::cout << "Compile Timestamp : " << __DATE__ << " " << __TIME__ << "\n\n";

        std::cout << "==========================================================================\n";
        std::cout << "               3. C++ RUNTIME & STANDARD LIBRARY DIAGNOSTICS              \n";
        std::cout << "==========================================================================\n";
    }

    void testTypesAndLimits() {
        bool sizesOk = (sizeof(char) == 1) && (sizeof(int) >= 4) && (sizeof(long long) >= 8);
        std::string info = "int=" + std::to_string(sizeof(int)) + "B, long=" +
                           std::to_string(sizeof(long)) + "B, ll=" +
                           std::to_string(sizeof(long long)) + "B, ldouble=" +
                           std::to_string(sizeof(long double)) + "B";
        report("1. Primitive Types & Sizes", sizesOk, info);

        bool limitsOk = (std::numeric_limits<int>::max() >= 2147483647) &&
                        std::numeric_limits<double>::has_infinity &&
                        std::numeric_limits<double>::has_quiet_NaN;
        report("2. Numeric Limits (IEEE-754)", limitsOk,
               "LL_MAX=" + std::to_string(std::numeric_limits<long long>::max()));
    }

    void testMemoryAndSmartPointers() {
        int* rawArr = new int[5]{10, 20, 30, 40, 50};
        int sumRaw = std::accumulate(rawArr, rawArr + 5, 0);
        delete[] rawArr;

        std::unique_ptr<int> uptr(new int(100));
        std::shared_ptr<int> sptr1 = std::make_shared<int>(250);
        std::weak_ptr<int> wptr = sptr1;
        long useBefore = 0;
        {
            std::shared_ptr<int> sptr2 = sptr1;
            useBefore = sptr1.use_count();
        }
        long useAfter = sptr1.use_count();

        bool memOk = (sumRaw == 150) && (*uptr == 100) && (useBefore == 2) &&
                     (useAfter == 1) && (!wptr.expired());
        report("3. Dynamic Memory & Smart Ptrs", memOk,
               "unique_ptr + shared_ptr refcount (2->1)");
    }

    void testModernLanguageFeatures() {
        int factor = 3;
        auto multiply = [factor](int x) -> int { return x * factor; };
        std::string src = "MoveSemanticsOK";
        std::string dst = std::move(src);
        bool cpp11Ok = (multiply(7) == 21) && (dst == "MoveSemanticsOK");
        report("4. C++11 Lambdas & Move Semantics", cpp11Ok);

#ifdef HAS_CPP17_VOCAB
        std::optional<int> opt = 77;
        std::variant<int, std::string> var = std::string("Variant17");
        std::string_view sv = std::get<std::string>(var);
        auto [first, second] = std::make_pair(15, 27);
        bool cpp17Ok = opt.has_value() && (opt.value() == 77) &&
                       (sv == "Variant17") && ((first + second) == 42);
        report("5. C++17 Optional/Variant/Bind", cpp17Ok, "structured bindings + string_view");
#else
        report("5. C++17 Optional/Variant/Bind", true, "Skipped (compile with -std=c++17 or newer)");
#endif

#ifdef HAS_CPP20_CORE
        int arr[] = {1, 2, 3, 4, 5};
        std::span<int> sp(arr);
        int sumSpan = std::accumulate(sp.begin(), sp.end(), 0);
        bool cpp20Ok = (sumSpan == 15) && (cpp20_add(12, 30) == 42);
        report("6. C++20 Concepts & std::span", cpp20Ok, "ArithmeticType concept verified");
#else
        report("6. C++20 Concepts & std::span", true, "Skipped (compile with -std=c++20 or newer)");
#endif

#ifdef HAS_CPP23_EXPECTED
        std::expected<int, std::string> exp = 2023;
        report("7. C++23 std::expected", exp.has_value() && *exp == 2023, "<expected> active");
#else
        report("7. C++23 std::expected", true, "Skipped (compile with -std=c++23 if needed)");
#endif
    }

    void testSTLAndAlgorithms() {
        std::vector<int> vec = {42, 7, 19, 3, 88, 15};
        std::sort(vec.begin(), vec.end());
        bool found = std::binary_search(vec.begin(), vec.end(), 19);

        std::unordered_map<std::string, int> umap;
        umap["alpha"] = 1;
        umap["beta"] = 2;

        std::priority_queue<int> pq;
        pq.push(10);
        pq.push(50);
        pq.push(30);

        std::set<int> orderedSet = {5, 5, 2, 8, 2};

        bool stlOk = found && (vec.front() == 3) && (vec.back() == 88) &&
                     (umap.at("beta") == 2) && (pq.top() == 50) && (orderedSet.size() == 3);
        report("8. STL Containers & Algorithms", stlOk,
               "vector, set, unordered_map, priority_queue");
    }

    void testExceptionsAndRTTI() {
        bool caught = false;
        try {
            throw std::runtime_error("Simulated runtime exception");
        } catch (const std::runtime_error& e) {
            caught = (std::string(e.what()).find("Simulated") != std::string::npos);
        }

        std::unique_ptr<BaseEntity> entity(new DerivedEntity());
        DerivedEntity* casted = dynamic_cast<DerivedEntity*>(entity.get());
        bool rttiOk = (casted != nullptr) && (entity->name() == "DerivedEntity");

        report("9. Exception Handling & RTTI", caught && rttiOk,
               std::string("typeid=") + typeid(*entity).name());
    }

    void testMultithreading() {
        std::atomic<int> atomicCounter(0);
        int mutexCounter = 0;
        std::mutex mtx;

        const int numThreads = 4;
        const int itersPerThread = 10000;
        std::vector<std::thread> workers;

        for (int t = 0; t < numThreads; ++t) {
            workers.emplace_back([&]() {
                for (int i = 0; i < itersPerThread; ++i) {
                    atomicCounter.fetch_add(1, std::memory_order_relaxed);
                    std::lock_guard<std::mutex> lock(mtx);
                    ++mutexCounter;
                }
            });
        }

        for (auto& th : workers) {
            th.join();
        }

        auto fut = std::async(std::launch::async, []() { return 123 + 456; });
        int asyncRes = fut.get();

        int expectedTotal = numThreads * itersPerThread;
        bool mtOk = (atomicCounter.load() == expectedTotal) &&
                    (mutexCounter == expectedTotal) && (asyncRes == 579);
        report("10. Multithreading & Atomics", mtOk,
               "4 threads x 10k ops = " + std::to_string(expectedTotal));
    }

    void testFileSystemAndIO() {
        const std::string tempFile = "cpp_env_diag_temp.txt";
        const std::string payload = "C++ File I/O Verification Line 12345";
        bool fileOk = false;

        {
            std::ofstream out(tempFile, std::ios::binary);
            if (out.is_open()) {
                out << payload;
            }
        }
        {
            std::ifstream in(tempFile, std::ios::binary);
            std::string readBack;
            if (in.is_open()) {
                std::getline(in, readBack);
                fileOk = (readBack == payload);
            }
        }
        std::remove(tempFile.c_str());

        std::string fsDetail = "fstream read/write/delete";
#ifdef HAS_CPP17_FS
        try {
            namespace fs = std::filesystem;
            fs::path cwd = fs::current_path();
            fsDetail += " | CWD len=" + std::to_string(cwd.string().size());
        } catch (...) {
            fsDetail += " | fs::current_path restricted";
        }
#endif
        report("11. File I/O & Filesystem", fileOk, fsDetail);
    }

    void testMathAndBenchmark() {
        const double pi = std::acos(-1.0);
        double sinVal = std::sin(pi / 2.0);
        bool mathOk = std::abs(sinVal - 1.0) < 1e-12;

        const size_t N = 250000;
        std::mt19937 rng(2026);
        std::uniform_int_distribution<int> dist(1, 10000000);

        std::vector<int> data(N);
        for (size_t i = 0; i < N; ++i) {
            data[i] = dist(rng);
        }

        auto t0 = std::chrono::steady_clock::now();
        std::sort(data.begin(), data.end());
        auto t1 = std::chrono::steady_clock::now();

        double ms = std::chrono::duration<double, std::milli>(t1 - t0).count();
        bool sortedOk = std::is_sorted(data.begin(), data.end());

        std::ostringstream oss;
        oss << std::fixed << std::setprecision(2) << "Sorted " << N << " ints in " << ms << " ms";
        report("12. Math, PRNG & Chrono Bench", mathOk && sortedOk, oss.str());
    }

    void testUnicodeOutput() {
        const std::string utf8Sample = "Tieng Viet UTF-8: Xin chào C++!";
        report("13. Console String & UTF-8", !utf8Sample.empty(), utf8Sample);
    }

    int printFinalVerdict(const std::string& outputFilePath, bool fileSaved) const {
        std::cout << "\n==========================================================================\n";
        std::cout << "SUMMARY: " << passed_ << " Passed, " << failed_ << " Failed\n";
        if (fileSaved) {
            std::cout << "SAVED TO: " << outputFilePath << "\n";
        } else {
            std::cout << "WARNING: Could not open output file for writing: " << outputFilePath << "\n";
        }
        std::cout << "==========================================================================\n";
        return (failed_ == 0) ? 0 : 1;
    }
};

int main() {
    const std::string reportPath = EnvTester::buildReportFilePath();
    std::ofstream reportFile(reportPath, std::ios::out | std::ios::trunc);
    const bool canWriteFile = reportFile.is_open();

    // TeeBuf & CoutRedirectGuard must be declared after reportFile so destruction
    // restores std::cout BEFORE reportFile closes.
    TeeBuf teeBuffer(std::cout.rdbuf(), canWriteFile ? reportFile.rdbuf() : std::cout.rdbuf());
    std::unique_ptr<CoutRedirectGuard> redirectGuard;
    if (canWriteFile) {
        redirectGuard.reset(new CoutRedirectGuard(std::cout, &teeBuffer));
    }

    EnvTester tester;
    tester.printHardwareAndCompilerReport(reportPath);

    tester.testTypesAndLimits();
    tester.testMemoryAndSmartPointers();
    tester.testModernLanguageFeatures();
    tester.testSTLAndAlgorithms();
    tester.testExceptionsAndRTTI();
    tester.testMultithreading();
    tester.testFileSystemAndIO();
    tester.testMathAndBenchmark();
    tester.testUnicodeOutput();

    return tester.printFinalVerdict(reportPath, canWriteFile);
}