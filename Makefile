# Requires: gcc-m68k-linux-gnu, python3 + pillow, mtools
CC = m68k-linux-gnu-gcc
CFLAGS = -m68000 -O2 -fomit-frame-pointer -ffreestanding -fno-builtin -fno-pic -fno-tree-loop-distribute-patterns \
         -fno-strict-aliasing -fno-delete-null-pointer-checks -fno-stack-protector -Wall -Ibuild $(EXTRA)
B = build
all: dist/NORRSKEN.PRG dist/NORRSKEN.ST
$(B)/data.c $(B)/data.h: tools/gen.py
	mkdir -p $(B) dist && python3 tools/gen.py $(B)
$(B)/start.o: src/start.S
	$(CC) -m68000 -c $< -o $@
$(B)/data.o: $(B)/data.c
	$(CC) $(CFLAGS) -c $< -o $@
$(B)/game.o: src/game.c $(B)/data.h
	$(CC) $(CFLAGS) -c $< -o $@
$(B)/game.elf: $(B)/start.o $(B)/game.o $(B)/data.o src/link.ld
	m68k-linux-gnu-ld -T src/link.ld --emit-relocs -o $@ $(B)/start.o $(B)/game.o $(B)/data.o
dist/NORRSKEN.PRG: $(B)/game.elf tools/elf2prg.py
	python3 tools/elf2prg.py $< $@
dist/NORRSKEN.ST: dist/NORRSKEN.PRG
	rm -f $@ && mformat -C -f 720 -v NORRSKEN -i $@ :: && mmd -i $@ ::AUTO && mcopy -i $@ dist/NORRSKEN.PRG ::AUTO/NORRSKEN.PRG
clean:
	rm -rf $(B)
.PHONY: all clean
