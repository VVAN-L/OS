GCCPREFIX ?= riscv64-unknown-elf-
QEMU ?= qemu-system-riscv64
dir := experiments/sched
out := obj/sched-bench
src := kern/init/entry.S $(dir)/policy.c $(dir)/bench.c libs/printfmt.c libs/string.c
inc := $(addprefix -I,libs kern/mm kern/trap kern/process kern/schedule kern/debug)
flags := -mcmodel=medany -O2 -g -ffreestanding -fno-builtin -nostdinc -nostdlib -msmall-data-limit=0 -ffunction-sections -fdata-sections

.PHONY: run
run: $(out)/bench.img
	@echo "Running scheduler benchmark (timeout 20s)..."
	@timeout -k 2s 20s $(QEMU) -machine virt -bios default -nographic -monitor none -device loader,file=$<,addr=0x80200000 </dev/null >$(out)/serial.log || { cat $(out)/serial.log; exit 1; }
	@sed -n '/SCHED BENCH/,$$p' $(out)/serial.log
	@grep -Fqx 'SCHED PASS' $(out)/serial.log || tr -d '\r' <$(out)/serial.log | grep -Fqx 'SCHED PASS'

$(out)/bench.img: $(src) $(dir)/policy.h $(dir)/bench.mk tools/kernel.ld $(wildcard libs/*.h kern/mm/*.h kern/schedule/*.h kern/process/*.h kern/trap/*.h)
	@mkdir -p $(out)
	$(GCCPREFIX)gcc $(flags) $(inc) -Wl,--gc-sections,--no-relax,-T,tools/kernel.ld $(src) -o $(out)/bench.elf
	$(GCCPREFIX)objcopy -O binary $(out)/bench.elf $@
