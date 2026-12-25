#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "efex-fel.h"
#include "efex-payloads.h"

#define SCRATCH_BASE 0x00010000u
#define SCRATCH_SIZE 256u
#define TARGET_ADDR 0x02001000u

extern struct payloads_ops aarch64_ops;

static uint8_t scratchpad[SCRATCH_SIZE];
static uint32_t target_value;
static int write_count;
static int exec_count;
static int read_count;

static const uint32_t expected_readl_payload[] = {
		0b11010101000010000111010100011111u, 0b11010101000000110011111110011111u, 0b11010101000000110011111111011111u,
		0b00011000000000000000000010100000u, 0b00010000000000000000000010100001u, 0b10111001010000000000000000000010u,
		0b10111001000000000000000000100010u, 0b11010110010111110000001111000000u,
};

static const uint32_t expected_writel_payload[] = {
		0b11010101000010000111010100011111u, 0b11010101000000110011111110011111u, 0b11010101000000110011111111011111u,
		0b00011000000000000000000010100000u, 0b00011000000000000000000010100001u, 0b10111001010000000000000000100010u,
		0b10111001000000000000000000000010u, 0b11010110010111110000001111000000u,
};

int sunxi_efex_fel_write(const struct sunxi_efex_ctx_t *ctx, uint32_t addr, const char *buf, ssize_t len) {
	if (ctx == NULL || buf == NULL || len < 0 || addr < SCRATCH_BASE) {
		return EFEX_ERR_INVALID_PARAM;
	}

	const uint32_t offset = addr - SCRATCH_BASE;
	if (offset >= SCRATCH_SIZE || (uint32_t) len > SCRATCH_SIZE - offset) {
		return EFEX_ERR_INVALID_PARAM;
	}

	memcpy(scratchpad + offset, buf, (size_t) len);
	write_count++;
	return EFEX_ERR_SUCCESS;
}

int sunxi_efex_fel_exec(const struct sunxi_efex_ctx_t *ctx, uint32_t addr) {
	uint32_t words[10];

	if (ctx == NULL || addr != SCRATCH_BASE) {
		return EFEX_ERR_INVALID_PARAM;
	}

	memcpy(words, scratchpad, sizeof(words));
	if (memcmp(words, expected_readl_payload, sizeof(expected_readl_payload)) == 0) {
		if (words[8] != TARGET_ADDR) {
			return EFEX_ERR_PROTOCOL;
		}
		words[9] = target_value;
		memcpy(scratchpad + 36, &words[9], sizeof(words[9]));
	} else if (memcmp(words, expected_writel_payload, sizeof(expected_writel_payload)) == 0) {
		if (words[8] != TARGET_ADDR) {
			return EFEX_ERR_PROTOCOL;
		}
		target_value = words[9];
	} else {
		return EFEX_ERR_PROTOCOL;
	}

	exec_count++;
	return EFEX_ERR_SUCCESS;
}

int sunxi_efex_fel_read(const struct sunxi_efex_ctx_t *ctx, uint32_t addr, char *buf, ssize_t len) {
	if (ctx == NULL || buf == NULL || len < 0 || addr != SCRATCH_BASE + 36 || len != sizeof(uint32_t)) {
		return EFEX_ERR_INVALID_PARAM;
	}

	memcpy(buf, scratchpad + 36, (size_t) len);
	read_count++;
	return EFEX_ERR_SUCCESS;
}

static int check(const int condition, const char *message) {
	if (!condition) {
		fprintf(stderr, "FAIL: %s\n", message);
		return 1;
	}
	return 0;
}

int main(void) {
	struct sunxi_efex_ctx_t ctx = {0};
	uint32_t result = 0;
	int failures = 0;

	ctx.resp.data_start_address = SCRATCH_BASE;

	target_value = 0x12345678u;
	failures +=
			check(aarch64_ops.readl(&ctx, TARGET_ADDR, &result) == EFEX_ERR_SUCCESS, "AArch64 read payload should run");
	failures += check(result == 0x12345678u, "AArch64 read payload should return target value");
	failures += check(exec_count == 1 && read_count == 1, "AArch64 read payload should execute and read result");

	target_value = 0;
	failures += check(aarch64_ops.writel(&ctx, 0x89abcdefu, TARGET_ADDR) == EFEX_ERR_SUCCESS,
					  "AArch64 write payload should run");
	failures += check(target_value == 0x89abcdefu, "AArch64 write payload should update target value");
	failures += check(exec_count == 2, "AArch64 write payload should execute");
	failures += check(write_count == 4, "Each payload should issue instruction and parameter writes");
	failures += check(aarch64_ops.readl(&ctx, TARGET_ADDR, NULL) == EFEX_ERR_NULL_PTR,
					  "AArch64 read payload should reject a null result pointer");

	if (failures != 0) {
		return 1;
	}

	printf("AArch64 payload tests passed\n");
	return 0;
}
