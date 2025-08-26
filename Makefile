freebee8:
	gcc -pthread freebee8.c -o freebee8
	strip freebee8
install:
	cp freebee8 ~/bin
clean:
	rm -f *.o
	rm -f freebee8
	rm -f *~
	rm -f logfile.freebee8
