#include "tool_common.h"

#include <ctype.h>

typedef struct text_builder {
  char *data;
  uint64_t size;
  uint64_t capacity;
} text_builder;

static asmer_status tb_reserve(text_builder *tb, uint64_t add) {
  uint64_t need = tb->size + add + 1u;
  char *next;
  if (need <= tb->capacity) {
    return ASMER_STATUS_OK;
  }
  if (tb->capacity == 0u) {
    tb->capacity = 1024u;
  }
  while (tb->capacity < need) {
    tb->capacity *= 2u;
  }
  next = (char *)realloc(tb->data, (size_t)tb->capacity);
  if (next == 0) {
    return ASMER_STATUS_OUT_OF_MEMORY;
  }
  tb->data = next;
  return ASMER_STATUS_OK;
}

static asmer_status tb_append(text_builder *tb, const char *text) {
  uint64_t len = strlen(text);
  asmer_status status = tb_reserve(tb, len);
  if (status != ASMER_STATUS_OK) {
    return status;
  }
  memcpy(tb->data + tb->size, text, (size_t)len);
  tb->size += len;
  tb->data[tb->size] = '\0';
  return ASMER_STATUS_OK;
}

static asmer_status tb_append_u32(text_builder *tb, uint32_t value) {
  char temp[32];
  snprintf(temp, sizeof(temp), "%u", value);
  return tb_append(tb, temp);
}

static void trim(char **start, char **end) {
  while (*start < *end && isspace((unsigned char)**start)) {
    *start += 1;
  }
  while (*end > *start && isspace((unsigned char)(*end)[-1])) {
    *end -= 1;
  }
}

static int starts_with(const char *text, const char *prefix) {
  return strncmp(text, prefix, strlen(prefix)) == 0;
}

static int parse_call_u32(const char *line, const char *prefix, uint32_t *value) {
  const char *p;
  char *endptr;
  unsigned long parsed;
  if (!starts_with(line, prefix)) {
    return 0;
  }
  p = line + strlen(prefix);
  parsed = strtoul(p, &endptr, 0);
  while (*endptr && isspace((unsigned char)*endptr)) {
    endptr += 1;
  }
  if (parsed > 0xFFFFFFFFul || strcmp(endptr, ");") != 0) {
    return 0;
  }
  *value = (uint32_t)parsed;
  return 1;
}

static asmer_status emit_syscall1(text_builder *asm_text, uint32_t syscall_id, uint32_t arg0) {
  asmer_status status;
  status = tb_append(asm_text, "  li r0, ");
  if (status != ASMER_STATUS_OK) return status;
  status = tb_append_u32(asm_text, arg0);
  if (status != ASMER_STATUS_OK) return status;
  status = tb_append(asm_text, "\n  sys ");
  if (status != ASMER_STATUS_OK) return status;
  status = tb_append_u32(asm_text, syscall_id);
  if (status != ASMER_STATUS_OK) return status;
  return tb_append(asm_text, "\n");
}

static asmer_status compile_statement(text_builder *asm_text, const char *line, char *diagnostic, uint64_t diagnostic_capacity) {
  uint32_t value;
  if (line[0] == '\0' || strcmp(line, "{") == 0 || strcmp(line, "}") == 0) {
    return ASMER_STATUS_OK;
  }
  if (strcmp(line, "return;") == 0) {
    return tb_append(asm_text, "  halt\n");
  }
  if (strcmp(line, "gfx.present();") == 0) {
    return tb_append(asm_text, "  sys 514\n");
  }
  if (strcmp(line, "input.poll();") == 0) {
    return tb_append(asm_text, "  sys 256\n");
  }
  if (parse_call_u32(line, "gfx.clear(", &value)) {
    return emit_syscall1(asm_text, ASMER_SYSCALL_GFX_CLEAR, value);
  }
  if (parse_call_u32(line, "gfx.set_mode(", &value)) {
    return emit_syscall1(asm_text, ASMER_SYSCALL_GFX_SET_MODE, value);
  }
  if (parse_call_u32(line, "audio.set_master(", &value)) {
    return emit_syscall1(asm_text, ASMER_SYSCALL_AUDIO_SET_MASTER, value);
  }
  if (parse_call_u32(line, "debug.breakpoint(", &value)) {
    (void)value;
    return tb_append(asm_text, "  sys 1284\n");
  }
  tool_diag(diagnostic, diagnostic_capacity, "unsupported AsC statement: %s", line);
  return ASMER_STATUS_UNSUPPORTED;
}

asmer_status asmer_asc_compile_source(const char *source,
                                      const asmer_assemble_options *options,
                                      asmer_byte_buffer *out,
                                      char *diagnostic,
                                      uint64_t diagnostic_capacity) {
  const char *main_fn;
  const char *body_start;
  const char *p;
  uint32_t depth = 1u;
  text_builder asm_text;
  asmer_status status;

  if (source == 0 || out == 0) {
    return ASMER_STATUS_INVALID_ARGUMENT;
  }
  memset(out, 0, sizeof(*out));
  memset(&asm_text, 0, sizeof(asm_text));

  main_fn = strstr(source, "fn main");
  if (main_fn == 0) {
    tool_diag(diagnostic, diagnostic_capacity, "AsC source must define fn main");
    return ASMER_STATUS_INVALID_ARGUMENT;
  }
  body_start = strchr(main_fn, '{');
  if (body_start == 0) {
    tool_diag(diagnostic, diagnostic_capacity, "fn main must have a body");
    return ASMER_STATUS_INVALID_ARGUMENT;
  }
  p = body_start + 1;

  status = tb_append(&asm_text, "main:\n");
  if (status != ASMER_STATUS_OK) {
    free(asm_text.data);
    return status;
  }

  while (*p && depth > 0u) {
    char line[256];
    uint32_t len = 0u;
    char *start;
    char *end;
    while (*p && *p != '\n') {
      if (len + 1u >= sizeof(line)) {
        free(asm_text.data);
        tool_diag(diagnostic, diagnostic_capacity, "AsC line too long");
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
    start = line;
    end = line + len;
    trim(&start, &end);
    if (start < end && *start == '}') {
      depth -= 1u;
      continue;
    }
    if (start < end && strchr(start, '{') != 0) {
      depth += 1u;
    }
    if (depth == 1u) {
      char stmt[256];
      if ((uint64_t)(end - start) >= sizeof(stmt)) {
        free(asm_text.data);
        return ASMER_STATUS_INVALID_ARGUMENT;
      }
      memcpy(stmt, start, (size_t)(end - start));
      stmt[end - start] = '\0';
      status = compile_statement(&asm_text, stmt, diagnostic, diagnostic_capacity);
      if (status != ASMER_STATUS_OK) {
        free(asm_text.data);
        return status;
      }
    }
  }

  if (depth != 0u) {
    free(asm_text.data);
    tool_diag(diagnostic, diagnostic_capacity, "unterminated fn main body");
    return ASMER_STATUS_INVALID_ARGUMENT;
  }
  status = tb_append(&asm_text, "  halt\n");
  if (status == ASMER_STATUS_OK) {
    status = asmer_aasm_assemble_source(asm_text.data, options, out, diagnostic, diagnostic_capacity);
  }
  free(asm_text.data);
  return status;
}
