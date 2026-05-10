defrag: defrag.c
	gcc -std=c11 -O0 -g -o defrag defrag.c
clean:
	rm -rf defrag disk_defrag