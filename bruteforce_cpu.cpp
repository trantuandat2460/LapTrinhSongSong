// ============================================================================
//  bruteforce_cpu.cpp
//  ---------------------------------------------------------------------------
//  Brute-force MD5 tren CPU: ban TUAN TU (baseline) va ban SONG SONG (OpenMP).
//
//  Y tuong: cho truoc hash muc tieu H, duyet moi ung vien trong keyspace,
//  bam tung ung vien roi so sanh voi H. Vi cac phep thu DOC LAP nhau
//  (embarrassingly parallel), ta chia keyspace cho nhieu luong de chay song song.
//
//  Cac khai niem song song the hien trong file (chuong 2-4 mon hoc):
//    - Phan ra mien  : #pragma omp for chia deu vong lap keyspace cho cac luong.
//    - Bien private  : moi luong co buffer chuoi/hash rieng -> khong tranh chap.
//    - Race condition: co 'stop' va bien 'found' dung chung -> bao ve bang critical.
//    - Ket thuc som  : tim thay thi bao cac luong khac dung (early-exit).
//
//  Bien dich:  g++ bruteforce_cpu.cpp -O2 -fopenmp -o bf_cpu
//  Chay:       ./bf_cpu <secret> <charset> [mode] [threads]
//     charset : lower | lowernum | alnum
//     mode    : seq  -> tuan tu 1 luong (baseline)
//               omp  -> OpenMP <threads> luong, dung khi tim thay
//               scan -> OpenMP <threads> luong, QUET TOAN BO keyspace
//                       (worst case - dung de do speedup SACH, xem bao cao 5.4)
//
//  Dau ra (1 dong CSV):
//     mode,charset,L,threads,keyspace,found_idx,time_ms,Mhash_s
// ============================================================================
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <chrono>
#include <string>
#include <omp.h>
#include "md5.h"
#include "common.h"
using namespace std;

int main(int argc, char** argv) {
    // ---- 1) Doc tham so dong lenh ----
    if (argc < 3) {
        fprintf(stderr, "Usage: %s <secret> <charset> [mode=seq|omp|scan] [threads]\n", argv[0]);
        return 1;
    }
    const char* secret = argv[1];                       // mat khau de TU SINH hash muc tieu
    string csname = argv[2];                            // ten charset
    string mode   = (argc > 3) ? argv[3] : "seq";       // che do chay
    int    T      = (argc > 4) ? atoi(argv[4]) : 1;     // so luong (mode omp/scan)

    // ---- 2) Chuan bi bai toan ----
    int nc; const char* C = charset::pick(csname, nc);  // bang ky tu + kich thuoc
    int L = (int)strlen(secret);                        // do dai = do dai secret
    uint64_t keyspace = keyspace_of(L, nc);             // so ung vien = nc^L

    // Tu bam 'secret' de co hash muc tieu. Muc dich hoc thuat: chuong trinh
    // KHONG biet truoc secret khi duyet, no chi biet 16 byte target.
    uint8_t target[16];
    md5::hash(secret, L, target);

    long long found = -1;                               // chi so tim thay (-1 = chua)
    auto t0 = chrono::steady_clock::now();              // bat dau do gio

    // ---- 3a) BAN TUAN TU (baseline) ----
    if (mode == "seq") {
        char s[16]; uint8_t h[16];
        for (uint64_t idx = 0; idx < keyspace; idx++) {
            idx_to_str(idx, L, C, nc, s);               // sinh ung vien tu chi so
            md5::hash(s, L, h);                         // bam
            if (md5::equal16(h, target)) {              // trung -> dung
                found = (long long)idx; break;
            }
        }
    }
    // ---- 3b) BAN SONG SONG (OpenMP) ----
    else {
        omp_set_num_threads(T);                         // dat so luong
        volatile bool stop = false;                     // co dung chung: da tim thay?
        bool full = (mode == "scan");                   // scan = quet het, khong dung som

        #pragma omp parallel
        {
            // Buffer RIENG cho moi luong (bien private) -> khong luong nao ghi
            // de len luong khac khi dang tinh toan.
            char s[16]; uint8_t h[16];

            // Chia deu vong lap keyspace cho cac luong (phan ra mien).
            // schedule(static): moi luong nhan mot dai lien tiep bang nhau.
            #pragma omp for schedule(static)
            for (uint64_t idx = 0; idx < keyspace; idx++) {
                if (!full && stop) continue;            // early-exit mem (chi mode omp)
                idx_to_str(idx, L, C, nc, s);
                md5::hash(s, L, h);
                if (md5::equal16(h, target)) {
                    // Ghi ket qua la thao tac tren bien DUNG CHUNG (found, stop):
                    // nhieu luong co the vao day -> bao ve bang vung critical
                    // de tranh race condition.
                    #pragma omp critical
                    { stop = true; found = (long long)idx; }
                }
            }
        }
    }

    // ---- 4) Do gio va in ket qua ----
    auto t1 = chrono::steady_clock::now();
    double ms = chrono::duration<double, milli>(t1 - t0).count();

    // So hash da tinh: mode scan (hoac khong thay) -> toan bo keyspace;
    // nguoc lai -> chi tinh toi cho tim thay (found+1).
    double hashes = (mode == "scan" || found < 0) ? (double)keyspace : (double)(found + 1);
    double mhs = hashes / ms / 1000.0;                  // trieu hash/giay

    printf("%s,%s,%d,%d,%llu,%lld,%.1f,%.2f\n",
           mode.c_str(), csname.c_str(), L, (mode == "seq" ? 1 : T),
           (unsigned long long)keyspace, found, ms, mhs);
    return 0;
}
