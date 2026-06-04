#include "tool_common.h"

#include <ctype.h>

typedef struct mira_text {
  char *data;
  uint64_t size;
  uint64_t capacity;
} mira_text;

static asmer_status append_text(mira_text *text, const char *value) {
  uint64_t len = strlen(value);
  uint64_t need = text->size + len + 1u;
  char *next;
  if (need > text->capacity) {
    if (text->capacity == 0u) {
      text->capacity = 1024u;
    }
    while (text->capacity < need) {
      text->capacity *= 2u;
    }
    next = (char *)realloc(text->data, (size_t)text->capacity);
    if (next == 0) {
      return ASMER_STATUS_OUT_OF_MEMORY;
    }
    text->data = next;
  }
  memcpy(text->data + text->size, value, (size_t)len);
  text->size += len;
  text->data[text->size] = '\0';
  return ASMER_STATUS_OK;
}

static asmer_status append_u32(mira_text *text, uint32_t value) {
  char temp[32];
  snprintf(temp, sizeof(temp), "%u", value);
  return append_text(text, temp);
}

static void trim(char **start, char **end) {
  while (*start < *end && isspace((unsigned char)**start)) {
    *start += 1;
  }
  while (*end > *start && isspace((unsigned char)(*end)[-1])) {
    *end -= 1;
  }
}

static int parse_call_u32(const char *line, const char *prefix, uint32_t *value) {
  const char *p;
  char *endptr;
  unsigned long parsed;
  if (strncmp(line, prefix, strlen(prefix)) != 0) {
    return 0;
  }
  p = line + strlen(prefix);
  parsed = strtoul(p, &endptr, 0);
  while (*endptr && isspace((unsigned char)*endptr)) {
    endptr += 1;
  }
  if (parsed > 0xFFFFFFFFul || strcmp(endptr, ")") != 0) {
    return 0;
  }
  *value = (uint32_t)parsed;
  return 1;
}

static asmer_status emit_sys1(mira_text *asm_text, uint32_t syscall_id, uint32_t arg0) {
  asmer_status status = append_text(asm_text, "  li r0, ");
  if (status != ASMER_STATUS_OK) return status;
  status = append_u32(asm_text, arg0);
  if (status != ASMER_STATUS_OK) return status;
  status = append_text(asm_text, "\n  sys ");
  if (status != ASMER_STATUS_OK) return status;
  status = append_u32(asm_text, syscall_id);
  if (status != ASMER_STATUS_OK) return status;
  return append_text(asm_text, "\n");
}

asmer_status asmer_mira_compile_source(const char *source,
                                       const asmer_assemble_options *options,
                                       asmer_byte_buffer *out,
                                       char *diagnostic,
                                       uint64_t diagnostic_capacity) {
  const char *fn = strstr(source, "def main");
  const char *p;
  mira_text asm_text;
  asmer_status status;
  uint32_t in_main = 0u;

  if (source == 0 || out == 0) {
    return ASMER_STATUS_INVALID_ARGUMENT;
  }
  memset(out, 0, sizeof(*out));
  memset(&asm_text, 0, sizeof(asm_text));
  if (fn == 0) {
    fn = strstr(source, "def on_draw");
  }
  if (fn == 0) {
    tool_diag(diagnostic, diagnostic_capacity, "Mira source must define main or on_draw");
    return ASMER_STATUS_INVALID_ARGUMENT;
  }
  (void)fn;
  status = append_text(&asm_text, "main:\n");
  if (status != ASMER_STATUS_OK) {
    return status;
  }

  p = source;
  while (*p) {
    char line[256];
    uint32_t len = 0u;
    char *start;
    char *end;
    uint32_t value;
    while (*p && *p != '\n') {
      if (len + 1u >= sizeof(line)) {
        free(asm_text.data);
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
    if (strncmp(start, "def main", 8u) == 0 || strncmp(start, "def on_draw", 11u) == 0) {
      in_main = 1u;
      continue;
    }
    if (strncmp(start, "def ", 4u) == 0) {
      in_main = 0u;
      continue;
    }
    if (!in_main || start == end || *start == '#') {
      continue;
    }
    {
      char stmt[256];
      if ((uint64_t)(end - start) >= sizeof(stmt)) {
        free(asm_text.data);
        return ASMER_STATUS_INVALID_ARGUMENT;
      }
      memcpy(stmt, start, (size_t)(end - start));
      stmt[end - start] = '\0';
      if (strcmp(stmt, "pass") == 0) {
        continue;
      } else if (parse_call_u32(stmt, "screen.clear(", &value)) {
        status = emit_sys1(&asm_text, ASMER_SYSCALL_GFX_CLEAR, value);
      } else if (parse_call_u32(stmt, "screen.set_mode(", &value)) {
        status = emit_sys1(&asm_text, ASMER_SYSCALL_GFX_SET_MODE, value);
      } else if (strcmp(stmt, "screen.present()") == 0) {
        status = append_text(&asm_text, "  sys 514\n");
      } else if (strcmp(stmt, "return") == 0) {
        status = append_text(&asm_text, "  halt\n");
      } else {
        free(asm_text.data);
        tool_diag(diagnostic, diagnostic_capacity, "unsupported Mira statement: %s", stmt);
        return ASMER_STATUS_UNSUPPORTED;
      }
      if (status != ASMER_STATUS_OK) {
        free(asm_text.data);
        return status;
      }
    }
  }

  status = append_text(&asm_text, "  halt\n");
  if (status == ASMER_STATUS_OK) {
    status = asmer_aasm_assemble_source(asm_text.data, options, out, diagnostic, diagnostic_capacity);
  }
  free(asm_text.data);
  return status;
}
