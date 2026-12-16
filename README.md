# Brute-force MD5 song song — BTL Lập trình song song (ET4435/ET6231)

Ba phiên bản của cùng một thuật toán brute-force dò mật khẩu từ hash MD5:
tuần tự (baseline), OpenMP (CPU đa luồng), OpenCL (GPU).

## Tệp

| Tệp | Vai trò |
|-----|---------|
| `md5.h` | MD5 phía host (chuỗi < 56 byte) |
| `common.h` | charset + ánh xạ chỉ số ↔ chuỗi |
| `bruteforce_cpu.cpp` | bản tuần tự + OpenMP |
| `md5_kernel.cl` | kernel MD5 trên device (OpenCL C) |
| `bruteforce_gpu.cpp` | host OpenCL, đo H2D/EXEC/D2H |
| `Makefile` | biên dịch `bf_cpu`, `bf_gpu` |

## Biên dịch

```bash
make            # cần g++ có OpenMP và một OpenCL SDK (-lOpenCL)
```

Nếu không có GPU nhưng muốn thử bản OpenCL trên CPU:
`sudo apt install pocl-opencl-icd ocl-icd-opencl-dev opencl-headers`

## Chạy

```bash
# bf_cpu <secret> <charset> <mode> <threads>
#   charset: lower | lowernum | alnum
#   mode   : seq | omp | scan   (scan = quét toàn bộ keyspace, worst case)
./bf_cpu razor lower seq          # tuần tự
./bf_cpu razor lower omp 8        # OpenMP 8 luồng
./bf_cpu zzzzz lower scan 8       # đo speedup sạch (worst case)

# bf_gpu <secret> <charset> [local_size] [chunk]
./bf_gpu razor lowernum 64
```

Đầu ra là một dòng CSV:
`mode,charset,L,threads,keyspace,found_idx,time_ms,Mhash_s`
(bản GPU in thêm dòng `H2D / EXEC / D2H` ra stderr).

## Lưu ý

- `secret` chỉ để **tự sinh hash mục tiêu** phục vụ học thuật; keyspace = |charset|^len(secret).
- Đo tăng tốc nên dùng `mode=scan` (worst case) để số liệu không bị nhiễu bởi vị trí mật khẩu.
- MD5 dùng cho mục đích nghiên cứu hiệu năng, không dùng bảo mật thật.

## Kết quả tham khảo (CPU 2 lõi, keyspace 26⁵)

| Phiên bản | Thời gian (ms) | M hash/s | Speedup |
|-----------|----------------|----------|---------|
| Tuần tự   | 2168,9 | 5,48  | 1,00× |
| OpenMP 2  | 1078,2 | 11,02 | 2,01× |
| OpenCL    | 1044,4 | 11,38 | 2,08× |
