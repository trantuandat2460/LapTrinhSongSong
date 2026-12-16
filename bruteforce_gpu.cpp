// ============================================================================
//  bruteforce_gpu.cpp  -  Host OpenCL cho brute-force MD5 tren GPU.
//  ---------------------------------------------------------------------------
//  Nhiem vu cua host (CPU dieu phoi):
//    1) Chon platform + device (uu tien GPU, khong co thi fallback CPU/pocl).
//    2) Bien dich kernel md5_kernel.cl luc chay (runtime compile).
//    3) Tao buffer, nap du lieu len device.
//    4) Duyet keyspace theo tung CHUNK: moi chunk phong 1 kernel, roi doc bo dem
//       'found' de kiem tra da tim thay chua (co the ket thuc som).
//    5) Do tach 3 pha: H2D (nap len) / EXEC (chay kernel) / D2H (doc ve).
//
//  Diem dang chu y: brute-force chi truyen vai chuc byte (hash + charset) va
//  doc ve 1 chi so -> H2D/D2H gan nhu = 0, thoi gian nam gan het o EXEC.
//  (Khac han bai toan sap xep, noi truyen du lieu H2D/D2H rat lon.)
//
//  Bien dich:  g++ bruteforce_gpu.cpp -O2 -lOpenCL -o bf_gpu
//  Chay:       ./bf_gpu <secret> <charset> [local_size] [chunk]
// ============================================================================
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <chrono>
#include <string>
#include <vector>
#define CL_TARGET_OPENCL_VERSION 200   // chon phien ban API de tranh canh bao
#include <CL/cl.h>
#include "md5.h"
#include "common.h"
using namespace std;

// Doc toan bo mot file text (dung de nap ma nguon kernel .cl).
static string load_file(const char* path) {
    FILE* f = fopen(path, "rb");
    if (!f) { fprintf(stderr, "Khong mo duoc %s\n", path); exit(1); }
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    string s(n, 0); size_t rd = fread(&s[0], 1, n, f); (void)rd; fclose(f);
    return s;
}
// Kiem tra ma loi OpenCL, thoat neu that bai.
static void check(cl_int e, const char* what) {
    if (e != CL_SUCCESS) { fprintf(stderr, "OpenCL loi %d tai %s\n", e, what); exit(1); }
}

int main(int argc, char** argv) {
    // ---- 1) Tham so ----
    if (argc < 3) { fprintf(stderr, "Usage: %s <secret> <charset> [local] [chunk]\n", argv[0]); return 1; }
    const char* secret = argv[1];
    string csname = argv[2];
    size_t   local = (argc > 3) ? (size_t)atoi(argv[3]) : 64;          // work-group size
    uint64_t chunk = (argc > 4) ? (uint64_t)atoll(argv[4]) : (1ull << 22); // 4M work-item/lan

    int nc; const char* C = charset::pick(csname, nc);
    int L = (int)strlen(secret);
    uint64_t keyspace = keyspace_of(L, nc);

    // Tu sinh hash muc tieu, tach thanh 4 word 32-bit de truyen vao kernel.
    uint8_t tg[16]; md5::hash(secret, L, tg);
    uint32_t t[4];  memcpy(t, tg, 16);

    // ---- 2) Chon platform + device ----
    cl_platform_id plat; cl_uint np;
    check(clGetPlatformIDs(1, &plat, &np), "GetPlatformIDs");
    cl_device_id dev; cl_uint nd;
    cl_int e = clGetDeviceIDs(plat, CL_DEVICE_TYPE_GPU, 1, &dev, &nd);   // uu tien GPU
    if (e != CL_SUCCESS)                                                 // khong co GPU...
        check(clGetDeviceIDs(plat, CL_DEVICE_TYPE_ALL, 1, &dev, &nd), "GetDeviceIDs"); // ...dung device bat ky
    char dname[256]; clGetDeviceInfo(dev, CL_DEVICE_NAME, sizeof(dname), dname, NULL);
    fprintf(stderr, "Device: %s\n", dname);

    // Context (moi truong) + command queue (co bat profiling de do EXEC).
    cl_context ctx = clCreateContext(NULL, 1, &dev, NULL, NULL, &e); check(e, "CreateContext");
    cl_command_queue q = clCreateCommandQueue(ctx, dev, CL_QUEUE_PROFILING_ENABLE, &e); check(e, "Queue");

    // ---- 3) Bien dich kernel luc chay ----
    string src = load_file("md5_kernel.cl");
    const char* sp = src.c_str(); size_t sl = src.size();
    cl_program prog = clCreateProgramWithSource(ctx, 1, &sp, &sl, &e); check(e, "CreateProgram");
    e = clBuildProgram(prog, 1, &dev, "", NULL, NULL);
    if (e != CL_SUCCESS) {                              // in log neu kernel loi cu phap
        char log[16384]; size_t ls;
        clGetProgramBuildInfo(prog, dev, CL_PROGRAM_BUILD_LOG, sizeof(log), log, &ls);
        fprintf(stderr, "Build log:\n%s\n", log); exit(1);
    }
    cl_kernel k = clCreateKernel(prog, "bruteforce", &e); check(e, "CreateKernel");

    // ---- 4) Tao buffer + nap du lieu (do pha H2D) ----
    double t_h2d = 0, t_exec = 0, t_d2h = 0;
    auto ta = chrono::steady_clock::now();
    cl_mem d_cs = clCreateBuffer(ctx, CL_MEM_READ_ONLY | CL_MEM_COPY_HOST_PTR, nc, (void*)C, &e); check(e, "buf cs");
    uint64_t found_init = keyspace;                    // sentinel "chua thay"
    cl_mem d_found = clCreateBuffer(ctx, CL_MEM_READ_WRITE | CL_MEM_COPY_HOST_PTR,
                                    sizeof(uint64_t), &found_init, &e); check(e, "buf found");
    auto tb = chrono::steady_clock::now();
    t_h2d += chrono::duration<double, milli>(tb - ta).count();

    // ---- 5) Duyet keyspace theo chunk ----
    uint64_t found = keyspace;
    for (uint64_t base = 0; base < keyspace && found == keyspace; base += chunk) {
        uint64_t n = keyspace - base; if (n > chunk) n = chunk;
        // Global work-size phai la boi cua local -> lam tron len; work-item du
        // se tu return trong kernel (idx >= keyspace).
        size_t global = ((n + local - 1) / local) * local;

        // Gan tham so cho kernel.
        clSetKernelArg(k, 0, sizeof(cl_mem), &d_cs);
        clSetKernelArg(k, 1, sizeof(int), &nc);
        clSetKernelArg(k, 2, sizeof(int), &L);
        clSetKernelArg(k, 3, sizeof(uint64_t), &keyspace);
        clSetKernelArg(k, 4, sizeof(uint64_t), &base);
        clSetKernelArg(k, 5, sizeof(uint32_t), &t[0]);
        clSetKernelArg(k, 6, sizeof(uint32_t), &t[1]);
        clSetKernelArg(k, 7, sizeof(uint32_t), &t[2]);
        clSetKernelArg(k, 8, sizeof(uint32_t), &t[3]);
        clSetKernelArg(k, 9, sizeof(cl_mem), &d_found);

        // Phong kernel + do thoi gian EXEC bang profiling event.
        cl_event ev;
        e = clEnqueueNDRangeKernel(q, k, 1, NULL, &global, &local, 0, NULL, &ev); check(e, "NDRange");
        clWaitForEvents(1, &ev);
        cl_ulong s0, s1;
        clGetEventProfilingInfo(ev, CL_PROFILING_COMMAND_START, sizeof(s0), &s0, NULL);
        clGetEventProfilingInfo(ev, CL_PROFILING_COMMAND_END,   sizeof(s1), &s1, NULL);
        t_exec += (s1 - s0) / 1e6;                     // ns -> ms
        clReleaseEvent(ev);

        // Doc bo dem found ve (do pha D2H) de kiem tra ket qua.
        auto tc = chrono::steady_clock::now();
        clEnqueueReadBuffer(q, d_found, CL_TRUE, 0, sizeof(uint64_t), &found, 0, NULL, NULL);
        auto td = chrono::steady_clock::now();
        t_d2h += chrono::duration<double, milli>(td - tc).count();
    }

    // ---- 6) Ket qua ----
    double total = t_h2d + t_exec + t_d2h;
    long long fi = (found == keyspace) ? -1 : (long long)found;
    double hashes = (fi < 0) ? (double)keyspace : (double)(fi + 1);
    double mhs = hashes / total / 1000.0;

    char r[16] = "(khong thay)";
    if (fi >= 0) idx_to_str((uint64_t)fi, L, C, nc, r);
    fprintf(stderr, "found=\"%s\"  H2D=%.1f EXEC=%.1f D2H=%.1f ms\n", r, t_h2d, t_exec, t_d2h);
    printf("opencl,%s,%d,%zu,%llu,%lld,%.1f,%.2f\n",
           csname.c_str(), L, local, (unsigned long long)keyspace, fi, total, mhs);

    // ---- 7) Giai phong tai nguyen ----
    clReleaseMemObject(d_cs); clReleaseMemObject(d_found);
    clReleaseKernel(k); clReleaseProgram(prog);
    clReleaseCommandQueue(q); clReleaseContext(ctx);
    return 0;
}
