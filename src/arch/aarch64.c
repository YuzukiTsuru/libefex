#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "efex-fel.h"
#include "efex-payloads.h"
#include "ending.h"

/*
 * AArch64 read/write payloads. The parameter words are written directly after
 * the instructions, so the literal loads and ADR offsets in these arrays must
 * stay in sync with their layouts below.
 */
const uint32_t sunxi_efex_aarch64_payload_readl[] = {
		WARP_INST(0b11010101000010000111010100011111), /* ic iallu */
		WARP_INST(0b11010101000000110011111110011111), /* dsb sy */
		WARP_INST(0b11010101000000110011111111011111), /* isb */
		WARP_INST(0b00011000000000000000000010100000), /* ldr w0, [pc, #20] */
		WARP_INST(0b00010000000000000000000010100001), /* adr x1, [pc, #20] */
		WARP_INST(0b10111001010000000000000000000010), /* ldr w2, [x0] */
		WARP_INST(0b10111001000000000000000000100010), /* str w2, [x1] */
		WARP_INST(0b11010110010111110000001111000000), /* ret */
};

const uint32_t sunxi_efex_aarch64_payload_writel[] = {
		WARP_INST(0b11010101000010000111010100011111), /* ic iallu */
		WARP_INST(0b11010101000000110011111110011111), /* dsb sy */
		WARP_INST(0b11010101000000110011111111011111), /* isb */
		WARP_INST(0b00011000000000000000000010100000), /* ldr w0, [pc, #20] */
		WARP_INST(0b00011000000000000000000010100001), /* ldr w1, [pc, #20] */
		WARP_INST(0b10111001010000000000000000100010), /* ldr w2, [x1] */
		WARP_INST(0b10111001000000000000000000000010), /* str w2, [x0] */
		WARP_INST(0b11010110010111110000001111000000), /* ret */
};

// Function to read a 32-bit value from the specified address for AArch64
static int payloads_readl(const struct sunxi_efex_ctx_t *ctx, const uint32_t addr, uint32_t *val) {
	if (!val) {
		return EFEX_ERR_NULL_PTR;
	}

	// Convert address to little-endian format before writing to memory
	uint32_t addr_le32 = cpu_to_le32(addr);
	uint32_t tmp_val = 0;
	int ret = EFEX_ERR_SUCCESS;

	ret = sunxi_efex_fel_write(ctx, ctx->resp.data_start_address, (const char *) sunxi_efex_aarch64_payload_readl,
							   sizeof(sunxi_efex_aarch64_payload_readl));
	if (ret != EFEX_ERR_SUCCESS) {
		return ret;
	}

	// Write the address to be read from into memory
	ret = sunxi_efex_fel_write(ctx, ctx->resp.data_start_address + sizeof(sunxi_efex_aarch64_payload_readl),
							   (const char *) &addr_le32, sizeof(addr_le32));
	if (ret != EFEX_ERR_SUCCESS) {
		return ret;
	}

	// Execute the AArch64 instructions starting at the given memory address
	ret = sunxi_efex_fel_exec(ctx, ctx->resp.data_start_address);
	if (ret != EFEX_ERR_SUCCESS) {
		return ret;
	}

	// Read the value from memory after execution
	ret = sunxi_efex_fel_read(
			ctx, ctx->resp.data_start_address + sizeof(sunxi_efex_aarch64_payload_readl) + sizeof(addr_le32),
			(char *) &tmp_val, sizeof(tmp_val));
	if (ret != EFEX_ERR_SUCCESS) {
		return ret;
	}

	// Store the value read from memory after converting it to host byte order
	*val = le32_to_cpu(tmp_val);

	// Return success
	return EFEX_ERR_SUCCESS;
}

// Function to write a 32-bit value to the specified address for AArch64
static int payloads_writel(const struct sunxi_efex_ctx_t *ctx, const uint32_t value, const uint32_t addr) {
	// Convert address and value to little-endian format before writing to memory
	const uint32_t params[2] = {
			cpu_to_le32(addr),
			cpu_to_le32(value),
	};

	int ret = EFEX_ERR_SUCCESS;

	ret = sunxi_efex_fel_write(ctx, ctx->resp.data_start_address, (const char *) sunxi_efex_aarch64_payload_writel,
							   sizeof(sunxi_efex_aarch64_payload_writel));
	if (ret != EFEX_ERR_SUCCESS) {
		return ret;
	}

	// Write the parameters (address and value) to memory
	ret = sunxi_efex_fel_write(ctx, ctx->resp.data_start_address + sizeof(sunxi_efex_aarch64_payload_writel),
							   (const char *) params, sizeof(params));
	if (ret != EFEX_ERR_SUCCESS) {
		return ret;
	}

	// Execute the AArch64 instructions starting at the given memory address
	ret = sunxi_efex_fel_exec(ctx, ctx->resp.data_start_address);
	if (ret != EFEX_ERR_SUCCESS) {
		return ret;
	}

	return EFEX_ERR_SUCCESS;
}

// Structure defining the operations for the AArch64 platform
struct payloads_ops aarch64_ops = {
		.name = "aarch64",
		.arch = ARCH_AARCH64,
		.readl = payloads_readl,
		.writel = payloads_writel,
};
