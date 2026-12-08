# Makefile - type "make" to build, "make mpi" for the optional MPI part
CXX      = g++
MPICXX   = mpic++
CXXFLAGS = -O2 -fopenmp -Wall

all: scheduler

scheduler: scheduler.cpp workload.h
	$(CXX) $(CXXFLAGS) -o scheduler scheduler.cpp

mpi: mpi_hybrid

mpi_hybrid: mpi_hybrid.cpp workload.h
	$(MPICXX) $(CXXFLAGS) -o mpi_hybrid mpi_hybrid.cpp

clean:
	rm -f scheduler mpi_hybrid

.PHONY: all mpi clean
