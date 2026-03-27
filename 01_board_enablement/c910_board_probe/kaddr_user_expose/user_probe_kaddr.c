#define _GNU_SOURCE

#include <errno.h>
#include <inttypes.h>
#include <setjmp.h>
#include <signal.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static sigjmp_buf g_jmp;
static volatile sig_atomic_t g_sig;
static volatile sig_atomic_t g_code;
static volatile uintptr_t g_addr;

static const char *segv_name(int code)
{
	switch (code) {
	case SEGV_MAPERR:
		return "SEGV_MAPERR";
	case SEGV_ACCERR:
		return "SEGV_ACCERR";
	default:
		return "SEGV_OTHER";
	}
}

static void fault_handler(int sig, siginfo_t *si, void *ctx)
{
	(void)ctx;
	g_sig = sig;
	g_code = si ? si->si_code : 0;
	g_addr = si ? (uintptr_t)si->si_addr : 0;
	siglongjmp(g_jmp, 1);
}

static void install_handlers(void)
{
	struct sigaction sa;

	memset(&sa, 0, sizeof(sa));
	sa.sa_sigaction = fault_handler;
	sa.sa_flags = SA_SIGINFO;
	sigemptyset(&sa.sa_mask);

	if (sigaction(SIGSEGV, &sa, NULL) != 0 ||
	    sigaction(SIGILL, &sa, NULL) != 0 ||
	    sigaction(SIGBUS, &sa, NULL) != 0) {
		perror("sigaction");
		exit(1);
	}
}

static void probe_read(uintptr_t addr)
{
	volatile unsigned char value = 0;

	g_sig = g_code = 0;
	g_addr = 0;

	printf("[read]  0x%016" PRIxPTR "\n", addr);
	if (sigsetjmp(g_jmp, 1) == 0) {
		value = *(volatile unsigned char *)addr;
		printf("  -> success, value=0x%02x\n", value);
	} else {
		printf("  -> signal=%d code=%d (%s) si_addr=%p\n",
		       g_sig, g_code,
		       g_sig == SIGSEGV ? segv_name(g_code) : "n/a",
		       (void *)g_addr);
	}
}

static void probe_exec(uintptr_t addr)
{
	void (*fn)(void) = (void (*)(void))addr;

	g_sig = g_code = 0;
	g_addr = 0;

	printf("[exec]  0x%016" PRIxPTR "\n", addr);
	if (sigsetjmp(g_jmp, 1) == 0) {
		fn();
		printf("  -> returned normally\n");
	} else {
		printf("  -> signal=%d code=%d (%s) si_addr=%p\n",
		       g_sig, g_code,
		       g_sig == SIGSEGV ? segv_name(g_code) : "n/a",
		       (void *)g_addr);
	}
}

static uintptr_t parse_hex_addr(const char *s)
{
	char *end = NULL;
	unsigned long long val;

	errno = 0;
	val = strtoull(s, &end, 0);
	if (errno != 0 || !end || *end != '\0') {
		fprintf(stderr, "invalid address: %s\n", s);
		exit(1);
	}
	return (uintptr_t)val;
}

static uintptr_t read_addr_from_proc(const char *path)
{
	FILE *fp;
	char line[256];

	fp = fopen(path, "r");
	if (!fp) {
		fprintf(stderr, "failed to open %s: %s\n", path, strerror(errno));
		exit(1);
	}

	while (fgets(line, sizeof(line), fp)) {
		const char *prefix = "stub_addr=";
		if (strncmp(line, prefix, strlen(prefix)) == 0) {
			char *nl = strchr(line, '\n');
			if (nl)
				*nl = '\0';
			fclose(fp);
			return parse_hex_addr(line + strlen(prefix));
		}
	}

	fclose(fp);
	fprintf(stderr, "did not find stub_addr=... in %s\n", path);
	exit(1);
}

static void usage(const char *prog)
{
	fprintf(stderr,
		"Usage:\n"
		"  %s --addr 0xffffffff...\n"
		"  %s --proc /proc/kaddr_user_expose\n"
		"Options:\n"
		"  --read-only   only perform the load probe\n"
		"  --exec-only   only perform the exec probe\n",
		prog, prog);
}

int main(int argc, char **argv)
{
	uintptr_t addr = 0;
	bool do_read = true;
	bool do_exec = true;
	int i;

	if (argc < 2) {
		usage(argv[0]);
		return 1;
	}

	for (i = 1; i < argc; ++i) {
		if (strcmp(argv[i], "--addr") == 0) {
			if (i + 1 >= argc) {
				usage(argv[0]);
				return 1;
			}
			addr = parse_hex_addr(argv[++i]);
		} else if (strcmp(argv[i], "--proc") == 0) {
			if (i + 1 >= argc) {
				usage(argv[0]);
				return 1;
			}
			addr = read_addr_from_proc(argv[++i]);
		} else if (strcmp(argv[i], "--read-only") == 0) {
			do_exec = false;
		} else if (strcmp(argv[i], "--exec-only") == 0) {
			do_read = false;
		} else {
			usage(argv[0]);
			return 1;
		}
	}

	if (addr == 0) {
		fprintf(stderr, "address is required\n");
		return 1;
	}

	install_handlers();

	printf("target = 0x%016" PRIxPTR "\n", addr);
	if (do_read)
		probe_read(addr);
	if (do_exec)
		probe_exec(addr);

	return 0;
}
