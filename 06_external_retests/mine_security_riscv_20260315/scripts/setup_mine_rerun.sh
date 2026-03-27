set -e
rm -rf /home/debian/Mine-security-riscv-main-rerun
cp -a /home/debian/Desktop/Mine-security-riscv-main /home/debian/Mine-security-riscv-main-rerun
cat > /home/debian/Mine-security-riscv-main-rerun/perf_counter_init.h <<'EOH'
#ifndef PERF_COUNTER_INIT_H
#define PERF_COUNTER_INIT_H
#define _GNU_SOURCE
#include <linux/perf_event.h>
#include <sys/syscall.h>
#include <sys/mman.h>
#include <sys/ioctl.h>
#include <stdint.h>
#include <string.h>
#include <unistd.h>
static int __perf_cycle_fd = -1;
static int __perf_inst_fd = -1;
static void *__perf_cycle_pg = (void*)-1;
static void *__perf_inst_pg = (void*)-1;
static size_t __perf_pg_sz = 0;
static int __perf_inited = 0;
static int __perf_open_hw(uint64_t cfg){ struct perf_event_attr pe; memset(&pe,0,sizeof(pe)); pe.type=PERF_TYPE_HARDWARE; pe.size=sizeof(pe); pe.config=cfg; pe.exclude_kernel=1; pe.exclude_hv=1; pe.disabled=1; return (int)syscall(SYS_perf_event_open,&pe,0,-1,-1,0);} 
static void __attribute__((constructor)) __perf_counter_ctor(void){ if(__perf_inited) return; __perf_inited=1; long pg=sysconf(_SC_PAGESIZE); if(pg<=0) return; __perf_pg_sz=(size_t)pg; __perf_cycle_fd=__perf_open_hw(PERF_COUNT_HW_CPU_CYCLES); if(__perf_cycle_fd>=0){ __perf_cycle_pg=mmap(NULL,__perf_pg_sz,PROT_READ,MAP_SHARED,__perf_cycle_fd,0); ioctl(__perf_cycle_fd, PERF_EVENT_IOC_RESET, 0); ioctl(__perf_cycle_fd, PERF_EVENT_IOC_ENABLE, 0);} __perf_inst_fd=__perf_open_hw(PERF_COUNT_HW_INSTRUCTIONS); if(__perf_inst_fd>=0){ __perf_inst_pg=mmap(NULL,__perf_pg_sz,PROT_READ,MAP_SHARED,__perf_inst_fd,0); ioctl(__perf_inst_fd, PERF_EVENT_IOC_RESET, 0); ioctl(__perf_inst_fd, PERF_EVENT_IOC_ENABLE, 0);} }
#endif
EOH
python3 - <<'PY'
from pathlib import Path
root=Path('/home/debian/Mine-security-riscv-main-rerun')
p=root/'rlibsc.h'
text=p.read_text()
if '#include "perf_counter_init.h"' not in text:
    text=text.replace('#include <stdint.h>\n', '#include <stdint.h>\n#include "perf_counter_init.h"\n', 1)
    p.write_text(text)
for rel in ['flush-fault/flush-fault.c','flush-fault/flush-ret.c','interrupt-timing/attacker.c','m-mode-instr-count/example.c']:
    p=root/rel
    text=p.read_text()
    inc='#include "../perf_counter_init.h"\n'
    if inc not in text:
        lines=text.splitlines(True)
        idx=0
        for i,l in enumerate(lines):
            if l.startswith('#include'):
                idx=i+1
        lines.insert(idx, inc)
        p.write_text(''.join(lines))
p=root/'spectre'/'spectre.c'
text=p.read_text()
text=text.replace('before = rdtime();', 'before = rdcycle();')
text=text.replace('after = rdtime();', 'after = rdcycle();')
p.write_text(text)
PY
