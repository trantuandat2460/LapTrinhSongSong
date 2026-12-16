# Makefile - Brute-force MD5 song song (BTL Lap trinh song song)
# Linux/WSL/MinGW voi g++. Can OpenMP va OpenCL SDK.

CXX      = g++
CXXFLAGS = -O2 -std=c++14
OMPFLAGS = -fopenmp
CLLIBS   = -lOpenCL

all: bf_cpu bf_gpu

bf_cpu: bruteforce_cpu.cpp md5.h common.h
	$(CXX) $(CXXFLAGS) $(OMPFLAGS) bruteforce_cpu.cpp -o bf_cpu

bf_gpu: bruteforce_gpu.cpp md5.h common.h md5_kernel.cl
	$(CXX) $(CXXFLAGS) bruteforce_gpu.cpp $(CLLIBS) -o bf_gpu

clean:
	rm -f bf_cpu bf_gpu

# Windows (MinGW), OpenCL SDK cua NVIDIA/Intel:
#   g++ -O2 bruteforce_gpu.cpp -I"%CUDA_PATH%\include" -L"%CUDA_PATH%\lib\x64" -lOpenCL -o bf_gpu.exe
