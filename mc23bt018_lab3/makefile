QUANTUM ?= 10

fifo_single:
	g++ -g single_core/fifo_scheduler.cpp -o single_core/fifo_single

npsjf_single:
	g++ -g single_core/npsjf_scheduler.cpp -o single_core/npsjf_single

psjf_single:
	g++ -g single_core/psjf_scheduler.cpp -o single_core/psjf_single

rr_single:
	g++ -g single_core/rr_scheduler.cpp -o single_core/rr_single

fifo_two_core:
	g++ -g two_core/fifo_two_core.cpp -o two_core/fifo_two_core

npsjf_two_core:
	g++ -g two_core/npsjf_two_core.cpp -o two_core/npsjf_two_core

psjf_two_core:
	g++ -g two_core/psjf_two_core.cpp -o two_core/psjf_two_core

rr_two_core:
	g++ -g two_core/rr_two_core.cpp -o two_core/rr_two_core


run_fifo_single: fifo_single
	./single_core/fifo_single FIFO process1.dat fifo_single1.txt
	./single_core/fifo_single FIFO process2.dat fifo_single2.txt
	./single_core/fifo_single FIFO process3.dat fifo_single3.txt

run_npsjf_single: npsjf_single
	./single_core/npsjf_single NPSJF process1.dat npsjf_single1.txt
	./single_core/npsjf_single NPSJF process2.dat npsjf_single2.txt
	./single_core/npsjf_single NPSJF process3.dat npsjf_single3.txt

run_psjf_single: psjf_single
	./single_core/psjf_single PSJF process1.dat psjf_single1.txt
	./single_core/psjf_single PSJF process2.dat psjf_single2.txt
	./single_core/psjf_single PSJF process3.dat psjf_single3.txt

run_rr_single: rr_single
	./single_core/rr_single RR process1.dat $(QUANTUM) rr_single1.txt
	./single_core/rr_single RR process2.dat $(QUANTUM) rr_single2.txt
	./single_core/rr_single RR process3.dat $(QUANTUM) rr_single3.txt

run_fifo_two_core: fifo_two_core
	./two_core/fifo_two_core FIFO-TWO-CORE process1.dat fifo_two_core1.txt
	./two_core/fifo_two_core FIFO-TWO-CORE process2.dat fifo_two_core2.txt
	./two_core/fifo_two_core FIFO-TWO-CORE process3.dat fifo_two_core3.txt

run_npsjf_two_core: npsjf_two_core
	./two_core/npsjf_two_core NPSJF-TWO-CORE process1.dat npsjf_two_core1.txt
	./two_core/npsjf_two_core NPSJF-TWO-CORE process2.dat npsjf_two_core2.txt
	./two_core/npsjf_two_core NPSJF-TWO-CORE process3.dat npsjf_two_core3.txt

run_psjf_two_core: psjf_two_core
	./two_core/psjf_two_core PSJF-TWO-CORE process1.dat psjf_two_core1.txt
	./two_core/psjf_two_core PSJF-TWO-CORE process2.dat psjf_two_core2.txt
	./two_core/psjf_two_core PSJF-TWO-CORE process3.dat psjf_two_core3.txt

run_rr_two_core: rr_two_core
	./two_core/rr_two_core RR-TWO-CORE process1.dat $(QUANTUM) rr_two_core1.txt
	./two_core/rr_two_core RR-TWO-CORE process2.dat $(QUANTUM) rr_two_core2.txt
	./two_core/rr_two_core RR-TWO-CORE process3.dat $(QUANTUM) rr_two_core3.txt

all: fifo_single npsjf_single psjf_single rr_single fifo_two_core npsjf_two_core psjf_two_core rr_two_core

clean:
	rm -f single_core/fifo_single single_core/npsjf_single single_core/psjf_single single_core/rr_single
	rm -f two_core/fifo_two_core two_core/npsjf_two_core two_core/psjf_two_core two_core/rr_two_core