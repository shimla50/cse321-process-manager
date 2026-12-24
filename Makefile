CC = gcc
CFLAGS = -Wall -Wextra -pthread

pm_sim: main.c pm.c pm.h
	$(CC) $(CFLAGS) -o pm_sim main.c pm.c

run: pm_sim
	./pm_sim thread0.txt thread1.txt

clean:
	rm -f pm_sim snapshots.txt

.PHONY: run clean
