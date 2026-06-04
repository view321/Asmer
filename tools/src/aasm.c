#include "tool_common.h"

#include <ctype.h>

#define AASM_MAX_SYMBOLS 1024u
#define AASM_MAX_FIXUPS 1024u
#define AASM_MAX_LINE 512u

typedef struct symbol {
  char name[64];
  uint32_t value;
  uint32_t defined;
  uint32_t is_const;
} symbol;

typedef struct fixup {
  char name[64];
  uint32_t offset;
  uint32_t opcode;
  uint32_t line;
} fixup;

typedef struct asm_ctx {
  uint8_t *bytes;
  uint64_t size;
  uint64_t capacity;
  uint32_t base;
  uint32_t pass;
  uint32_t offset;
  uint32_t line_no;
  symbol symbols[AASM_MAX_SYMBOLS];
  uint32_t symbol_count;
  fixup fixups[AASM_MAX_FIXUPS];
  uint32_t fixup_count;
  char *diagnostic;
  uint64_t diagnostic_capacity;
} asm_ctx;

typedef struct opcode_info {
  const char *name;
  uint32_t opcode;
  uint32_t format;
  uint32_t cycles;
} opcode_info;

enum {
  F_NONE,
  F_R,
  F_RR,
  F_RRR,
  F_RK12,
  F_RRK12,
  F_J24,
  F_U24,
  F_EXT32,
  F_STORE,
  F_IN,
  F_OUT
};

static const opcode_info OPCODES[] = {
  {"nop", ASMER_OPCODE_NOP, F_NONE, 1u},
  {"halt", ASMER_OPCODE_HALT, F_NONE, 1u},
  {"wait", ASMER_OPCODE_WAIT, F_U24, 1u},
  {"trap", ASMER_OPCODE_TRAP, F_U24, 1u},
  {"sys", ASMER_OPCODE_SYS, F_U24, 1u},
  {"ei", ASMER_OPCODE_EI, F_NONE, 1u},
  {"di", ASMER_OPCODE_DI, F_NONE, 1u},
  {"iret", ASMER_OPCODE_IRET, F_NONE, 1u},
  {"mov", ASMER_OPCODE_MOV, F_RR, 1u},
  {"ldi", ASMER_OPCODE_LDI, F_EXT32, 2u},
  {"ldk", ASMER_OPCODE_LDK, F_RK12, 1u},
  {"lea", ASMER_OPCODE_LEA, F_RRK12, 1u},
  {"ld8", ASMER_OPCODE_LD8, F_IN, 2u},
  {"lds8", ASMER_OPCODE_LDS8, F_IN, 2u},
  {"ld16", ASMER_OPCODE_LD16, F_IN, 2u},
  {"lds16", ASMER_OPCODE_LDS16, F_IN, 2u},
  {"ld32", ASMER_OPCODE_LD32, F_IN, 2u},
  {"st8", ASMER_OPCODE_ST8, F_STORE, 2u},
  {"st16", ASMER_OPCODE_ST16, F_STORE, 2u},
  {"st32", ASMER_OPCODE_ST32, F_STORE, 2u},
  {"add", ASMER_OPCODE_ADD, F_RRR, 1u},
  {"addi", ASMER_OPCODE_ADDI, F_RRK12, 1u},
  {"sub", ASMER_OPCODE_SUB, F_RRR, 1u},
  {"subi", ASMER_OPCODE_SUBI, F_RRK12, 1u},
  {"mul", ASMER_OPCODE_MUL, F_RRR, 3u},
  {"div", ASMER_OPCODE_DIV, F_RRR, 12u},
  {"mod", ASMER_OPCODE_MOD, F_RRR, 12u},
  {"neg", ASMER_OPCODE_NEG, F_RR, 1u},
  {"and", ASMER_OPCODE_AND, F_RRR, 1u},
  {"or", ASMER_OPCODE_OR, F_RRR, 1u},
  {"xor", ASMER_OPCODE_XOR, F_RRR, 1u},
  {"not", ASMER_OPCODE_NOT, F_RR, 1u},
  {"shl", ASMER_OPCODE_SHL, F_RRR, 1u},
  {"shr", ASMER_OPCODE_SHR, F_RRR, 1u},
  {"sar", ASMER_OPCODE_SAR, F_RRR, 1u},
  {"shli", ASMER_OPCODE_SHLI, F_RRK12, 1u},
  {"shri", ASMER_OPCODE_SHRI, F_RRK12, 1u},
  {"sari", ASMER_OPCODE_SARI, F_RRK12, 1u},
  {"rol", ASMER_OPCODE_ROL, F_RRR, 1u},
  {"ror", ASMER_OPCODE_ROR, F_RRR, 1u},
  {"cmp", ASMER_OPCODE_CMP, F_RR, 1u},
  {"cmpi", ASMER_OPCODE_CMPI, F_RK12, 1u},
  {"test", ASMER_OPCODE_TEST, F_RR, 1u},
  {"jmp", ASMER_OPCODE_JMP, F_J24, 2u},
  {"beq", ASMER_OPCODE_BEQ, F_J24, 2u},
  {"bne", ASMER_OPCODE_BNE, F_J24, 2u},
  {"blt", ASMER_OPCODE_BLT, F_J24, 2u},
  {"ble", ASMER_OPCODE_BLE, F_J24, 2u},
  {"bgt", ASMER_OPCODE_BGT, F_J24, 2u},
  {"bge", ASMER_OPCODE_BGE, F_J24, 2u},
  {"bcs", ASMER_OPCODE_BCS, F_J24, 2u},
  {"bcc", ASMER_OPCODE_BCC, F_J24, 2u},
  {"call", ASMER_OPCODE_CALL, F_J24, 4u},
  {"callr", ASMER_OPCODE_CALLR, F_R, 4u},
  {"ret", ASMER_OPCODE_RET, F_NONE, 4u},
  {"tail", ASMER_OPCODE_TAIL, F_R, 2u},
  {"push", ASMER_OPCODE_PUSH, F_R, 2u},
  {"pop", ASMER_OPCODE_POP, F_R, 2u},
  {"enter", ASMER_OPCODE_ENTER, F_RK12, 4u},
  {"leave", ASMER_OPCODE_LEAVE, F_NONE, 4u},
  {"fmul", ASMER_OPCODE_FMUL, F_RRR, 5u},
  {"fdiv", ASMER_OPCODE_FDIV, F_RRR, 16u},
  {"ffloor", ASMER_OPCODE_FFLOOR, F_RR, 1u},
  {"fceil", ASMER_OPCODE_FCEIL, F_RR, 1u},
  {"in", ASMER_OPCODE_IN, F_IN, 3u},
  {"out", ASMER_OPCODE_OUT, F_OUT, 3u},
  {"dma", ASMER_OPCODE_DMA, F_U24, 4u},
  {0, 0u, 0u, 0u}
};

static void trim_span(char **start, char **end) {
  while (*start < *end && isspace((unsigned char)**start)) {
    *start += 1;
  }
  while (*end > *start && isspace((unsigned char)(*end)[-1])) {
    *end -= 1;
  }
}

static void lower_ascii(char *text) {
  while (*text) {
    *text = (char)tolower((unsigned char)*text);
    text += 1;
  }
}

static int span_to_string(char *start, char *end, char *out, uint64_t cap) {
  uint64_t len;
  trim_span(&start, &end);
  len = (uint64_t)(end - start);
  if (cap == 0u || len + 1u > cap) {
    return 0;
  }
  memcpy(out, start, (size_t)len);
  out[len] = '\0';
  return 1;
}

static const opcode_info *find_opcode(const char *name) {
  const opcode_info *op = OPCODES;
  while (op->name != 0) {
    if (strcmp(op->name, name) == 0) {
      return op;
    }
    op += 1;
  }
  return 0;
}

static symbol *find_symbol(asm_ctx *ctx, const char *name) {
  uint32_t i;
  for (i = 0u; i < ctx->symbol_count; ++i) {
    if (strcmp(ctx->symbols[i].name, name) == 0) {
      return &ctx->symbols[i];
    }
  }
  return 0;
}

static asmer_status define_symbol(asm_ctx *ctx, const char *name, uint32_t value, uint32_t is_const) {
  symbol *sym = find_symbol(ctx, name);
  if (sym != 0) {
    if (sym->defined && sym->value != value) {
      tool_diag(ctx->diagnostic, ctx->diagnostic_capacity, "line %u: duplicate symbol '%s'", ctx->line_no, name);
      return ASMER_STATUS_INVALID_ARGUMENT;
    }
    sym->value = value;
    sym->defined = 1u;
    sym->is_const = is_const;
    return ASMER_STATUS_OK;
  }
  if (ctx->symbol_count >= AASM_MAX_SYMBOLS) {
    tool_diag(ctx->diagnostic, ctx->diagnostic_capacity, "line %u: too many symbols", ctx->line_no);
    return ASMER_STATUS_LIMIT;
  }
  sym = &ctx->symbols[ctx->symbol_count++];
  memset(sym, 0, sizeof(*sym));
  strncpy(sym->name, name, sizeof(sym->name) - 1u);
  sym->value = value;
  sym->defined = 1u;
  sym->is_const = is_const;
  return ASMER_STATUS_OK;
}

static asmer_status reserve_bytes(asm_ctx *ctx, uint64_t count) {
  if (ctx->pass == 1u) {
    ctx->offset += (uint32_t)count;
    return ASMER_STATUS_OK;
  }
  if (ctx->size + count > ctx->capacity) {
    tool_diag(ctx->diagnostic, ctx->diagnostic_capacity, "internal assembler buffer overflow");
    return ASMER_STATUS_BUFFER_TOO_SMALL;
  }
  memset(ctx->bytes + ctx->size, 0, (size_t)count);
  ctx->size += count;
  ctx->offset += (uint32_t)count;
  return ASMER_STATUS_OK;
}

static asmer_status emit8(asm_ctx *ctx, uint8_t value) {
  if (ctx->pass == 1u) {
    ctx->offset += 1u;
    return ASMER_STATUS_OK;
  }
  if (ctx->size + 1u > ctx->capacity) {
    return ASMER_STATUS_BUFFER_TOO_SMALL;
  }
  ctx->bytes[ctx->size++] = value;
  ctx->offset += 1u;
  return ASMER_STATUS_OK;
}

static asmer_status emit16(asm_ctx *ctx, uint16_t value) {
  if (ctx->pass == 1u) {
    ctx->offset += 2u;
    return ASMER_STATUS_OK;
  }
  if (ctx->size + 2u > ctx->capacity) {
    return ASMER_STATUS_BUFFER_TOO_SMALL;
  }
  tool_set_le16(ctx->bytes + ctx->size, value);
  ctx->size += 2u;
  ctx->offset += 2u;
  return ASMER_STATUS_OK;
}

static asmer_status emit32(asm_ctx *ctx, uint32_t value) {
  if (ctx->pass == 1u) {
    ctx->offset += 4u;
    return ASMER_STATUS_OK;
  }
  if (ctx->size + 4u > ctx->capacity) {
    return ASMER_STATUS_BUFFER_TOO_SMALL;
  }
  tool_set_le32(ctx->bytes + ctx->size, value);
  ctx->size += 4u;
  ctx->offset += 4u;
  return ASMER_STATUS_OK;
}

static int parse_register_token(const char *text, uint32_t *reg) {
  char *end = 0;
  long value;
  if (text[0] != 'r' && text[0] != 'R') {
    return 0;
  }
  value = strtol(text + 1, &end, 10);
  if (*end != '\0' || value < 0 || value > 15) {
    return 0;
  }
  *reg = (uint32_t)value;
  return 1;
}

static int parse_number_literal(const char *text, int32_t *out) {
  int sign = 1;
  uint64_t value = 0u;
  uint32_t base = 10u;
  const char *p = text;
  if (*p == '-') {
    sign = -1;
    p += 1;
  } else if (*p == '+') {
    p += 1;
  }
  if (p[0] == '0' && (p[1] == 'x' || p[1] == 'X')) {
    base = 16u;
    p += 2;
  } else if (p[0] == '0' && (p[1] == 'b' || p[1] == 'B')) {
    base = 2u;
    p += 2;
  }
  if (*p == '\0') {
    return 0;
  }
  while (*p) {
    int digit;
    if (*p == '_') {
      p += 1;
      continue;
    }
    if (*p >= '0' && *p <= '9') {
      digit = *p - '0';
    } else if (*p >= 'a' && *p <= 'f') {
      digit = 10 + *p - 'a';
    } else if (*p >= 'A' && *p <= 'F') {
      digit = 10 + *p - 'A';
    } else {
      return 0;
    }
    if ((uint32_t)digit >= base) {
      return 0;
    }
    value = value * base + (uint32_t)digit;
    p += 1;
  }
  if (sign < 0) {
    if (value > 2147483648ull) {
      return 0;
    }
    *out = value == 2147483648ull ? (int32_t)0x80000000u : -(int32_t)value;
  } else {
    if (value > 0xFFFFFFFFull) {
      return 0;
    }
    *out = (int32_t)(uint32_t)value;
  }
  return 1;
}

static int parse_value(asm_ctx *ctx, const char *text, int32_t *out) {
  symbol *sym;
  if (parse_number_literal(text, out)) {
    return 1;
  }
  sym = find_symbol(ctx, text);
  if (sym != 0 && sym->defined) {
    *out = (int32_t)sym->value;
    return 1;
  }
  return 0;
}

static asmer_status split_operands(char *text, char operands[][128], uint32_t *count) {
  char *p = text;
  char *start = text;
  uint32_t depth = 0u;
  uint32_t out_count = 0u;
  *count = 0u;
  while (1) {
    char ch = *p;
    if (ch == '[' || ch == '{' || ch == '(') {
      depth += 1u;
    } else if ((ch == ']' || ch == '}' || ch == ')') && depth > 0u) {
      depth -= 1u;
    }
    if ((ch == ',' && depth == 0u) || ch == '\0') {
      char *end = p;
      if (out_count >= 8u) {
        return ASMER_STATUS_INVALID_ARGUMENT;
      }
      if (!span_to_string(start, end, operands[out_count], 128u)) {
        return ASMER_STATUS_INVALID_ARGUMENT;
      }
      out_count += 1u;
      if (ch == '\0') {
        break;
      }
      start = p + 1;
    }
    p += 1;
  }
  if (out_count == 1u && operands[0][0] == '\0') {
    out_count = 0u;
  }
  *count = out_count;
  return ASMER_STATUS_OK;
}

static int parse_memory_operand(asm_ctx *ctx, const char *text, uint32_t *base_reg, int32_t *imm) {
  char inner[128];
  char *p;
  char *plus;
  char *minus;
  char reg_text[32];
  char imm_text[64];
  if (text[0] != '[') {
    return 0;
  }
  {
    uint64_t len = strlen(text);
    if (len < 3u || text[len - 1u] != ']') {
      return 0;
    }
    if (len - 2u >= sizeof(inner)) {
      return 0;
    }
    memcpy(inner, text + 1, (size_t)(len - 2u));
    inner[len - 2u] = '\0';
  }
  p = inner;
  while (*p && isspace((unsigned char)*p)) {
    p += 1;
  }
  plus = strchr(p, '+');
  minus = strchr(p + 1, '-');
  if (plus != 0 || minus != 0) {
    char *op = plus != 0 ? plus : minus;
    char *rs = p;
    char *re = op;
    char *is = op + 1;
    char *ie = inner + strlen(inner);
    trim_span(&rs, &re);
    trim_span(&is, &ie);
    if (!span_to_string(rs, re, reg_text, sizeof(reg_text)) ||
        !span_to_string(is, ie, imm_text, sizeof(imm_text)) ||
        !parse_register_token(reg_text, base_reg) ||
        !parse_value(ctx, imm_text, imm)) {
      return 0;
    }
    if (*op == '-') {
      *imm = -*imm;
    }
  } else {
    char *rs = p;
    char *re = inner + strlen(inner);
    trim_span(&rs, &re);
    if (!span_to_string(rs, re, reg_text, sizeof(reg_text)) ||
        !parse_register_token(reg_text, base_reg)) {
      return 0;
    }
    *imm = 0;
  }
  return 1;
}

static asmer_status check_k12(asm_ctx *ctx, int32_t value) {
  if (value < -2048 || value > 2047) {
    tool_diag(ctx->diagnostic, ctx->diagnostic_capacity, "line %u: immediate %d outside signed K12 range", ctx->line_no, value);
    return ASMER_STATUS_INVALID_ARGUMENT;
  }
  return ASMER_STATUS_OK;
}

static uint32_t encode_abc_k(uint32_t opcode, uint32_t a, uint32_t b, uint32_t c, uint32_t k) {
  return (opcode << 24) | ((a & 15u) << 20) | ((b & 15u) << 16) | ((c & 15u) << 12) | (k & 0xFFFu);
}

static asmer_status emit_j24(asm_ctx *ctx, uint32_t opcode, const char *target_name) {
  symbol *sym = find_symbol(ctx, target_name);
  uint32_t pc = ctx->base + ctx->offset;
  int64_t delta;
  int64_t words;
  if (ctx->pass == 1u) {
    return emit32(ctx, opcode << 24);
  }
  if (sym == 0 || !sym->defined) {
    tool_diag(ctx->diagnostic, ctx->diagnostic_capacity, "line %u: undefined label '%s'", ctx->line_no, target_name);
    return ASMER_STATUS_INVALID_ARGUMENT;
  }
  delta = (int64_t)(int32_t)sym->value - (int64_t)(int32_t)(pc + 4u);
  if ((delta & 3ll) != 0ll) {
    tool_diag(ctx->diagnostic, ctx->diagnostic_capacity, "line %u: unaligned branch target '%s'", ctx->line_no, target_name);
    return ASMER_STATUS_INVALID_ARGUMENT;
  }
  words = delta / 4ll;
  if (words < -8388608ll || words > 8388607ll) {
    tool_diag(ctx->diagnostic, ctx->diagnostic_capacity, "line %u: branch target out of J24 range", ctx->line_no);
    return ASMER_STATUS_INVALID_ARGUMENT;
  }
  return emit32(ctx, (opcode << 24) | ((uint32_t)words & 0x00FFFFFFu));
}

static asmer_status emit_instruction(asm_ctx *ctx, char *mnemonic, char *operand_text) {
  char operands[8][128];
  uint32_t count = 0u;
  const opcode_info *op;
  asmer_status status;

  lower_ascii(mnemonic);
  if (strcmp(mnemonic, "b") == 0) {
    strcpy(mnemonic, "jmp");
  }

  status = split_operands(operand_text, operands, &count);
  if (status != ASMER_STATUS_OK) {
    tool_diag(ctx->diagnostic, ctx->diagnostic_capacity, "line %u: invalid operand list", ctx->line_no);
    return status;
  }

  if (strcmp(mnemonic, "li") == 0) {
    uint32_t reg;
    int32_t value = 0;
    if (count != 2u || !parse_register_token(operands[0], &reg)) {
      tool_diag(ctx->diagnostic, ctx->diagnostic_capacity, "line %u: expected li rN, value", ctx->line_no);
      return ASMER_STATUS_INVALID_ARGUMENT;
    }
    if (!parse_value(ctx, operands[1], &value)) {
      if (ctx->pass != 1u) {
        tool_diag(ctx->diagnostic, ctx->diagnostic_capacity, "line %u: unresolved immediate '%s'", ctx->line_no, operands[1]);
        return ASMER_STATUS_INVALID_ARGUMENT;
      }
      status = emit32(ctx, encode_abc_k(ASMER_OPCODE_LDI, reg, 0u, 0u, 0u));
      if (status != ASMER_STATUS_OK) {
        return status;
      }
      return emit32(ctx, 0u);
    }
    if (value >= -2048 && value <= 2047) {
      return emit32(ctx, encode_abc_k(ASMER_OPCODE_LDK, reg, 0u, 0u, (uint32_t)value));
    }
    status = emit32(ctx, encode_abc_k(ASMER_OPCODE_LDI, reg, 0u, 0u, 0u));
    if (status != ASMER_STATUS_OK) {
      return status;
    }
    return emit32(ctx, (uint32_t)value);
  }

  if (strcmp(mnemonic, "ret") == 0 && count == 1u) {
    uint32_t reg;
    if (!parse_register_token(operands[0], &reg)) {
      tool_diag(ctx->diagnostic, ctx->diagnostic_capacity, "line %u: expected ret rN", ctx->line_no);
      return ASMER_STATUS_INVALID_ARGUMENT;
    }
    status = emit32(ctx, encode_abc_k(ASMER_OPCODE_MOV, 0u, reg, 0u, 0u));
    if (status != ASMER_STATUS_OK) {
      return status;
    }
    return emit32(ctx, ASMER_OPCODE_RET << 24);
  }

  op = find_opcode(mnemonic);
  if (op == 0) {
    tool_diag(ctx->diagnostic, ctx->diagnostic_capacity, "line %u: unknown instruction '%s'", ctx->line_no, mnemonic);
    return ASMER_STATUS_INVALID_ARGUMENT;
  }

  switch (op->format) {
    case F_NONE:
      if (count != 0u) {
        goto bad_operands;
      }
      return emit32(ctx, op->opcode << 24);
    case F_R: {
      uint32_t a;
      if (count != 1u || !parse_register_token(operands[0], &a)) {
        goto bad_operands;
      }
      return emit32(ctx, encode_abc_k(op->opcode, a, 0u, 0u, 0u));
    }
    case F_RR: {
      uint32_t a;
      uint32_t b;
      if (count != 2u || !parse_register_token(operands[0], &a) || !parse_register_token(operands[1], &b)) {
        goto bad_operands;
      }
      return emit32(ctx, encode_abc_k(op->opcode, a, b, 0u, 0u));
    }
    case F_RRR: {
      uint32_t a;
      uint32_t b;
      uint32_t c;
      if (count != 3u || !parse_register_token(operands[0], &a) || !parse_register_token(operands[1], &b) ||
          !parse_register_token(operands[2], &c)) {
        goto bad_operands;
      }
      return emit32(ctx, encode_abc_k(op->opcode, a, b, c, 0u));
    }
    case F_RK12: {
      uint32_t a;
      int32_t imm;
      if (count != 2u || !parse_register_token(operands[0], &a) || !parse_value(ctx, operands[1], &imm)) {
        goto bad_operands;
      }
      status = check_k12(ctx, imm);
      if (status != ASMER_STATUS_OK) {
        return status;
      }
      return emit32(ctx, encode_abc_k(op->opcode, a, 0u, 0u, (uint32_t)imm));
    }
    case F_RRK12: {
      uint32_t a;
      uint32_t b;
      int32_t imm;
      if (count != 3u || !parse_register_token(operands[0], &a) || !parse_register_token(operands[1], &b) ||
          !parse_value(ctx, operands[2], &imm)) {
        goto bad_operands;
      }
      status = check_k12(ctx, imm);
      if (status != ASMER_STATUS_OK) {
        return status;
      }
      return emit32(ctx, encode_abc_k(op->opcode, a, b, 0u, (uint32_t)imm));
    }
    case F_J24:
      if (count != 1u) {
        goto bad_operands;
      }
      return emit_j24(ctx, op->opcode, operands[0]);
    case F_U24: {
      int32_t imm;
      if (count != 1u || !parse_value(ctx, operands[0], &imm) || (uint32_t)imm > 0x00FFFFFFu) {
        goto bad_operands;
      }
      return emit32(ctx, (op->opcode << 24) | ((uint32_t)imm & 0x00FFFFFFu));
    }
    case F_EXT32: {
      uint32_t a;
      int32_t imm = 0;
      if (count != 2u || !parse_register_token(operands[0], &a)) {
        goto bad_operands;
      }
      if (!parse_value(ctx, operands[1], &imm) && ctx->pass != 1u) {
        goto bad_operands;
      }
      status = emit32(ctx, encode_abc_k(op->opcode, a, 0u, 0u, 0u));
      if (status != ASMER_STATUS_OK) {
        return status;
      }
      return emit32(ctx, (uint32_t)imm);
    }
    case F_IN: {
      uint32_t a;
      uint32_t b;
      int32_t imm;
      if (count != 2u || !parse_register_token(operands[0], &a) || !parse_memory_operand(ctx, operands[1], &b, &imm)) {
        goto bad_operands;
      }
      status = check_k12(ctx, imm);
      if (status != ASMER_STATUS_OK) {
        return status;
      }
      return emit32(ctx, encode_abc_k(op->opcode, a, b, 0u, (uint32_t)imm));
    }
    case F_STORE:
    case F_OUT: {
      uint32_t a;
      uint32_t b;
      int32_t imm;
      if (count != 2u || !parse_memory_operand(ctx, operands[0], &a, &imm) || !parse_register_token(operands[1], &b)) {
        goto bad_operands;
      }
      status = check_k12(ctx, imm);
      if (status != ASMER_STATUS_OK) {
        return status;
      }
      return emit32(ctx, encode_abc_k(op->opcode, a, b, 0u, (uint32_t)imm));
    }
    default:
      break;
  }

bad_operands:
  tool_diag(ctx->diagnostic, ctx->diagnostic_capacity, "line %u: invalid operands for %s", ctx->line_no, mnemonic);
  return ASMER_STATUS_INVALID_ARGUMENT;
}

static asmer_status emit_string(asm_ctx *ctx, const char *text) {
  const char *p = text;
  uint64_t len = strlen(text);
  if (len < 2u || text[0] != '"' || text[len - 1u] != '"') {
    tool_diag(ctx->diagnostic, ctx->diagnostic_capacity, "line %u: expected string literal", ctx->line_no);
    return ASMER_STATUS_INVALID_ARGUMENT;
  }
  p += 1;
  while (*p && p[1] != '\0') {
    if (*p == '\\') {
      p += 1;
      if (*p == 'n') {
        emit8(ctx, (uint8_t)'\n');
      } else if (*p == 'r') {
        emit8(ctx, (uint8_t)'\r');
      } else if (*p == 't') {
        emit8(ctx, (uint8_t)'\t');
      } else if (*p == '\\' || *p == '"' || *p == '0') {
        emit8(ctx, (uint8_t)(*p == '0' ? 0 : *p));
      } else {
        tool_diag(ctx->diagnostic, ctx->diagnostic_capacity, "line %u: unsupported string escape", ctx->line_no);
        return ASMER_STATUS_INVALID_ARGUMENT;
      }
    } else {
      emit8(ctx, (uint8_t)*p);
    }
    p += 1;
  }
  return emit8(ctx, 0u);
}

static asmer_status handle_directive(asm_ctx *ctx, char *directive, char *args) {
  lower_ascii(directive);
  if (strcmp(directive, ".section") == 0 || strcmp(directive, ".global") == 0 ||
      strcmp(directive, ".extern") == 0 || strcmp(directive, ".func") == 0 ||
      strcmp(directive, ".end") == 0 || strcmp(directive, ".include") == 0) {
    return ASMER_STATUS_OK;
  }
  if (strcmp(directive, ".const") == 0) {
    char operands[8][128];
    uint32_t count = 0u;
    int32_t value;
    if (strchr(args, ',') != 0) {
      if (split_operands(args, operands, &count) != ASMER_STATUS_OK) {
        count = 0u;
      }
    } else {
      char *start = args;
      char *end = args + strlen(args);
      char *mid;
      trim_span(&start, &end);
      mid = start;
      while (mid < end && !isspace((unsigned char)*mid)) {
        mid += 1;
      }
      if (span_to_string(start, mid, operands[0], sizeof(operands[0])) &&
          span_to_string(mid, end, operands[1], sizeof(operands[1]))) {
        count = 2u;
      }
    }
    if (count != 2u || !parse_value(ctx, operands[1], &value)) {
      tool_diag(ctx->diagnostic, ctx->diagnostic_capacity, "line %u: expected .const name, value", ctx->line_no);
      return ASMER_STATUS_INVALID_ARGUMENT;
    }
    return define_symbol(ctx, operands[0], (uint32_t)value, 1u);
  }
  if (strcmp(directive, ".align") == 0) {
    int32_t n;
    uint32_t pad;
    if (!parse_value(ctx, args, &n) || n <= 0 || (n & (n - 1)) != 0) {
      tool_diag(ctx->diagnostic, ctx->diagnostic_capacity, "line %u: .align requires power of two", ctx->line_no);
      return ASMER_STATUS_INVALID_ARGUMENT;
    }
    pad = ((uint32_t)n - (ctx->offset & ((uint32_t)n - 1u))) & ((uint32_t)n - 1u);
    return reserve_bytes(ctx, pad);
  }
  if (strcmp(directive, ".space") == 0) {
    int32_t n;
    if (!parse_value(ctx, args, &n) || n < 0) {
      tool_diag(ctx->diagnostic, ctx->diagnostic_capacity, "line %u: .space requires non-negative size", ctx->line_no);
      return ASMER_STATUS_INVALID_ARGUMENT;
    }
    return reserve_bytes(ctx, (uint32_t)n);
  }
  if (strcmp(directive, ".string") == 0) {
    return emit_string(ctx, args);
  }
  if (strcmp(directive, ".byte") == 0 || strcmp(directive, ".half") == 0 || strcmp(directive, ".word") == 0) {
    char operands[8][128];
    uint32_t count = 0u;
    uint32_t i;
    if (split_operands(args, operands, &count) != ASMER_STATUS_OK || count == 0u) {
      tool_diag(ctx->diagnostic, ctx->diagnostic_capacity, "line %u: invalid data directive", ctx->line_no);
      return ASMER_STATUS_INVALID_ARGUMENT;
    }
    for (i = 0u; i < count; ++i) {
      int32_t value;
      if (!parse_value(ctx, operands[i], &value)) {
        tool_diag(ctx->diagnostic, ctx->diagnostic_capacity, "line %u: invalid data value", ctx->line_no);
        return ASMER_STATUS_INVALID_ARGUMENT;
      }
      if (strcmp(directive, ".byte") == 0) {
        emit8(ctx, (uint8_t)value);
      } else if (strcmp(directive, ".half") == 0) {
        emit16(ctx, (uint16_t)value);
      } else {
        emit32(ctx, (uint32_t)value);
      }
    }
    return ASMER_STATUS_OK;
  }
  tool_diag(ctx->diagnostic, ctx->diagnostic_capacity, "line %u: unknown directive '%s'", ctx->line_no, directive);
  return ASMER_STATUS_INVALID_ARGUMENT;
}

static void strip_comment(char *line) {
  uint32_t in_string = 0u;
  char *p = line;
  while (*p) {
    if (*p == '"' && (p == line || p[-1] != '\\')) {
      in_string = !in_string;
    }
    if (*p == ';' && !in_string) {
      *p = '\0';
      return;
    }
    p += 1;
  }
}

static asmer_status process_line(asm_ctx *ctx, char *line) {
  char *start = line;
  char *end;
  char *colon;
  char *space;
  char head[64];
  char tail[AASM_MAX_LINE];

  strip_comment(line);
  end = line + strlen(line);
  trim_span(&start, &end);
  if (start == end) {
    return ASMER_STATUS_OK;
  }

  colon = strchr(start, ':');
  if (colon != 0) {
    char name[64];
    char *label_start = start;
    char *label_end = colon;
    if (!span_to_string(label_start, label_end, name, sizeof(name))) {
      return ASMER_STATUS_INVALID_ARGUMENT;
    }
    if (define_symbol(ctx, name, ctx->base + ctx->offset, 0u) != ASMER_STATUS_OK) {
      return ASMER_STATUS_INVALID_ARGUMENT;
    }
    start = colon + 1;
    end = line + strlen(line);
    trim_span(&start, &end);
    if (start == end) {
      return ASMER_STATUS_OK;
    }
  }

  space = start;
  while (space < end && !isspace((unsigned char)*space)) {
    space += 1;
  }
  if (!span_to_string(start, space, head, sizeof(head))) {
    return ASMER_STATUS_INVALID_ARGUMENT;
  }
  if (!span_to_string(space, end, tail, sizeof(tail))) {
    return ASMER_STATUS_INVALID_ARGUMENT;
  }

  if (head[0] == '.') {
    return handle_directive(ctx, head, tail);
  }
  return emit_instruction(ctx, head, tail);
}

static asmer_status run_pass(asm_ctx *ctx, const char *source, uint32_t pass) {
  const char *p = source;
  ctx->pass = pass;
  ctx->offset = 0u;
  ctx->line_no = 1u;
  if (pass == 2u) {
    ctx->size = 0u;
  }
  while (*p) {
    char line[AASM_MAX_LINE];
    uint32_t len = 0u;
    while (*p && *p != '\n') {
      if (len + 1u >= sizeof(line)) {
        tool_diag(ctx->diagnostic, ctx->diagnostic_capacity, "line %u: line too long", ctx->line_no);
        return ASMER_STATUS_INVALID_ARGUMENT;
      }
      if (*p != '\r') {
        line[len++] = *p;
      }
      p += 1;
    }
    if (*p == '\n') {
      p += 1;
    }
    line[len] = '\0';
    {
      asmer_status status = process_line(ctx, line);
      if (status != ASMER_STATUS_OK) {
        return status;
      }
    }
    ctx->line_no += 1u;
  }
  return ASMER_STATUS_OK;
}

asmer_status asmer_aasm_assemble_source(const char *source,
                                        const asmer_assemble_options *options,
                                        asmer_byte_buffer *out,
                                        char *diagnostic,
                                        uint64_t diagnostic_capacity) {
  asm_ctx ctx;
  asmer_status status;
  uint32_t capacity;

  if (source == 0 || out == 0) {
    return ASMER_STATUS_INVALID_ARGUMENT;
  }
  memset(out, 0, sizeof(*out));
  memset(&ctx, 0, sizeof(ctx));
  ctx.base = options != 0 && options->base_address != 0u ? options->base_address : (ASMER_FIXED_ROM_START + ASMER_BOOT_BLOCK_SIZE);
  ctx.diagnostic = diagnostic;
  ctx.diagnostic_capacity = diagnostic_capacity;

  status = run_pass(&ctx, source, 1u);
  if (status != ASMER_STATUS_OK) {
    return status;
  }

  capacity = ctx.offset == 0u ? 1u : ctx.offset;
  ctx.bytes = tool_alloc(capacity);
  if (ctx.bytes == 0) {
    return ASMER_STATUS_OUT_OF_MEMORY;
  }
  ctx.capacity = capacity;

  status = run_pass(&ctx, source, 2u);
  if (status != ASMER_STATUS_OK) {
    free(ctx.bytes);
    return status;
  }

  out->bytes = ctx.bytes;
  out->size = ctx.size;
  return ASMER_STATUS_OK;
}

void asmer_byte_buffer_free(asmer_byte_buffer *buffer) {
  if (buffer == 0) {
    return;
  }
  free(buffer->bytes);
  buffer->bytes = 0;
  buffer->size = 0u;
}
