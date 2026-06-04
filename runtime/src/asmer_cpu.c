#include "asmer_internal.h"

#include <limits.h>

static int32_t sign_extend12(uint32_t value) {
  int32_t signed_value = (int32_t)(value & 0xFFFu);
  if (signed_value >= 0x800) {
    signed_value -= 0x1000;
  }
  return signed_value;
}

static int32_t sign_extend24(uint32_t value) {
  int32_t signed_value = (int32_t)(value & 0x00FFFFFFu);
  if (signed_value >= 0x00800000) {
    signed_value -= 0x01000000;
  }
  return signed_value;
}

static uint32_t branch_target(uint32_t pc, uint32_t raw24) {
  int32_t words = sign_extend24(raw24);
  return (uint32_t)(pc + 4u + ((uint32_t)words * 4u)) & ASMER_ADDRESS_MASK;
}

static void add_cycles(asmer_runtime *runtime, uint32_t cycles) {
  runtime->cpu.cycles += cycles;
  runtime->cycles_this_frame += cycles;
}

static asmer_status fault(asmer_runtime *runtime, uint32_t code) {
  asmer_runtime_set_fault(runtime, code);
  return ASMER_STATUS_RUNTIME_FAULT;
}

static uint32_t zn_bits(uint32_t value) {
  return (value == 0u ? ASMER_FLAG_Z : 0u) | ((value & 0x80000000u) ? ASMER_FLAG_N : 0u);
}

static void set_logic_flags(asmer_runtime *runtime, uint32_t value) {
  runtime->cpu.flags = (runtime->cpu.flags & (ASMER_FLAG_I | ASMER_FLAG_K | ASMER_FLAG_F | ASMER_FLAG_T)) | zn_bits(value);
}

static void set_add_flags(asmer_runtime *runtime, uint32_t b, uint32_t c, uint32_t result) {
  uint32_t carry = result < b ? ASMER_FLAG_C : 0u;
  uint32_t overflow = (~(b ^ c) & (b ^ result) & 0x80000000u) ? ASMER_FLAG_V : 0u;
  runtime->cpu.flags = (runtime->cpu.flags & (ASMER_FLAG_I | ASMER_FLAG_K | ASMER_FLAG_F | ASMER_FLAG_T)) |
                       zn_bits(result) | carry | overflow;
}

static void set_sub_flags(asmer_runtime *runtime, uint32_t b, uint32_t c, uint32_t result) {
  uint32_t carry = b >= c ? ASMER_FLAG_C : 0u;
  uint32_t overflow = ((b ^ c) & (b ^ result) & 0x80000000u) ? ASMER_FLAG_V : 0u;
  runtime->cpu.flags = (runtime->cpu.flags & (ASMER_FLAG_I | ASMER_FLAG_K | ASMER_FLAG_F | ASMER_FLAG_T)) |
                       zn_bits(result) | carry | overflow;
}

static uint32_t sar32(uint32_t value, uint32_t amount) {
  amount &= 31u;
  if (amount == 0u || (value & 0x80000000u) == 0u) {
    return value >> amount;
  }
  return (value >> amount) | (0xFFFFFFFFu << (32u - amount));
}

static int64_t sar64(int64_t value, uint32_t amount) {
  uint64_t u = (uint64_t)value;
  if (amount == 0u || value >= 0) {
    return (int64_t)(u >> amount);
  }
  return (int64_t)((u >> amount) | (UINT64_MAX << (64u - amount)));
}

static asmer_status read_instruction(asmer_runtime *runtime, uint32_t pc, uint32_t *word) {
  if ((pc & 3u) != 0u) {
    return fault(runtime, ASMER_FAULT_MISALIGNED_MEMORY);
  }
  if (!asmer_runtime_can_execute(pc)) {
    return fault(runtime, ASMER_FAULT_EXECUTE_PERMISSION);
  }
  return asmer_runtime_read32(runtime, pc, word);
}

static asmer_status push32(asmer_runtime *runtime, uint32_t value) {
  runtime->cpu.r[15] = (runtime->cpu.r[15] - 4u) & ASMER_ADDRESS_MASK;
  return asmer_runtime_write32(runtime, runtime->cpu.r[15], value);
}

static asmer_status pop32(asmer_runtime *runtime, uint32_t *value) {
  asmer_status status = asmer_runtime_read32(runtime, runtime->cpu.r[15], value);
  if (status == ASMER_STATUS_OK) {
    runtime->cpu.r[15] = (runtime->cpu.r[15] + 4u) & ASMER_ADDRESS_MASK;
  }
  return status;
}

static asmer_status do_syscall(asmer_runtime *runtime, uint32_t syscall_id) {
  asmer_cpu_state before = runtime->cpu;
  (void)before;

  switch (syscall_id) {
    case ASMER_SYSCALL_YIELD:
      runtime->waiting = 1u;
      runtime->cpu.r[0] = 0u;
      break;
    case ASMER_SYSCALL_EXIT:
      runtime->exit_requested = 1u;
      runtime->exit_code = (int32_t)runtime->cpu.r[0];
      break;
    case ASMER_SYSCALL_FRAME:
      runtime->cpu.r[0] = (uint32_t)runtime->frame_index;
      break;
    case ASMER_SYSCALL_CYCLES:
      runtime->cpu.r[0] = (uint32_t)runtime->cpu.cycles;
      runtime->cpu.r[1] = (uint32_t)(runtime->cpu.cycles >> 32);
      break;
    case ASMER_SYSCALL_PROFILE:
      runtime->cpu.r[0] = (uint32_t)runtime->cycles_this_frame;
      runtime->cpu.r[1] = 0u;
      runtime->cpu.r[2] = 0u;
      break;
    case ASMER_SYSCALL_SLEEP_FRAMES:
      runtime->waiting = runtime->cpu.r[0] == 0u ? 1u : runtime->cpu.r[0];
      runtime->cpu.r[0] = 0u;
      break;
    case ASMER_SYSCALL_INPUT_POLL:
      runtime->cpu.r[0] = 0u;
      break;
    case ASMER_SYSCALL_INPUT_DOWN:
      runtime->cpu.r[0] = runtime->cpu.r[0] < 32u ? ((runtime->input.actions_down >> runtime->cpu.r[0]) & 1u) : 0u;
      break;
    case ASMER_SYSCALL_INPUT_PRESSED:
      runtime->cpu.r[0] = runtime->cpu.r[0] < 32u ? ((runtime->input.actions_pressed >> runtime->cpu.r[0]) & 1u) : 0u;
      break;
    case ASMER_SYSCALL_INPUT_RELEASED:
      runtime->cpu.r[0] = runtime->cpu.r[0] < 32u ? ((runtime->input.actions_released >> runtime->cpu.r[0]) & 1u) : 0u;
      break;
    case ASMER_SYSCALL_INPUT_AXIS:
      runtime->cpu.r[0] = runtime->cpu.r[0] < ASMER_INPUT_AXIS_COUNT ? (uint32_t)runtime->input.axes[runtime->cpu.r[0]] : 0u;
      break;
    case ASMER_SYSCALL_INPUT_POINTER:
      if (runtime->cpu.r[0] < ASMER_INPUT_POINTER_COUNT) {
        asmer_pointer_state pointer = runtime->input.pointers[runtime->cpu.r[0]];
        runtime->cpu.r[0] = pointer.active;
        runtime->cpu.r[1] = (uint32_t)pointer.x;
        runtime->cpu.r[2] = (uint32_t)pointer.y;
        runtime->cpu.r[3] = pointer.buttons;
      } else {
        runtime->cpu.r[0] = 0u;
        runtime->cpu.r[1] = 0u;
        runtime->cpu.r[2] = 0u;
        runtime->cpu.r[3] = 0u;
      }
      break;
    case ASMER_SYSCALL_INPUT_TEXT_READ: {
      uint32_t dst = runtime->cpu.r[0];
      uint32_t max_bytes = runtime->cpu.r[1];
      uint32_t count = runtime->input.text_len < max_bytes ? runtime->input.text_len : max_bytes;
      uint32_t i;
      for (i = 0u; i < count; ++i) {
        if (asmer_runtime_write8(runtime, dst + i, runtime->input.text[i]) != ASMER_STATUS_OK) {
          return ASMER_STATUS_RUNTIME_FAULT;
        }
      }
      runtime->cpu.r[0] = count;
      break;
    }
    case ASMER_SYSCALL_GFX_SET_MODE:
      asmer_runtime_set_video_mode(runtime, runtime->cpu.r[0]);
      runtime->cpu.r[0] = 0u;
      break;
    case ASMER_SYSCALL_GFX_CLEAR:
      asmer_runtime_clear_video(runtime, (uint8_t)(runtime->cpu.r[0] & 255u));
      runtime->cpu.r[0] = 0u;
      break;
    case ASMER_SYSCALL_GFX_PRESENT:
      runtime->cpu.r[0] = 0u;
      break;
    case ASMER_SYSCALL_GFX_PALETTE_SET:
      if (runtime->cpu.r[0] >= ASMER_PALETTE_ENTRIES) {
        runtime->cpu.r[0] = (uint32_t)ASMER_SYSCALL_ERR_INVALID;
      } else {
        uint32_t offset = ASMER_VRAM_START + runtime->cpu.r[0] * 2u;
        runtime->memory[offset] = (uint8_t)(runtime->cpu.r[1] & 255u);
        runtime->memory[offset + 1u] = (uint8_t)((runtime->cpu.r[1] >> 8) & 255u);
        runtime->cpu.r[0] = 0u;
      }
      break;
    case ASMER_SYSCALL_GFX_COMMAND_SUBMIT:
      if (asmer_runtime_submit_gpu_commands(runtime, runtime->cpu.r[0], runtime->cpu.r[1]) != ASMER_STATUS_OK) {
        return ASMER_STATUS_RUNTIME_FAULT;
      }
      runtime->cpu.r[0] = 0u;
      break;
    case ASMER_SYSCALL_GFX_SPRITE:
    case ASMER_SYSCALL_GFX_TILEMAP_SET:
    case ASMER_SYSCALL_GFX_TILEMAP_SCROLL:
    case ASMER_SYSCALL_GFX_SHADER_SET:
    case ASMER_SYSCALL_GFX_SHADER_UNIFORM:
      runtime->cpu.r[0] = 0u;
      break;
    case ASMER_SYSCALL_AUDIO_SET_MASTER:
      if (asmer_runtime_write32(runtime, 0x0D2008u, runtime->cpu.r[0]) != ASMER_STATUS_OK) {
        return ASMER_STATUS_RUNTIME_FAULT;
      }
      runtime->cpu.r[0] = 0u;
      break;
    case ASMER_SYSCALL_AUDIO_SFX_STOP:
      if (runtime->cpu.r[0] < ASMER_APU_VOICES) {
        uint32_t base = 0x0D2100u + runtime->cpu.r[0] * 0x20u;
        uint32_t ctrl = 0u;
        asmer_runtime_write32(runtime, base, ctrl);
      }
      runtime->cpu.r[0] = 0u;
      break;
    case ASMER_SYSCALL_AUDIO_SFX_PLAY:
    case ASMER_SYSCALL_AUDIO_MUSIC_PLAY:
    case ASMER_SYSCALL_AUDIO_MUSIC_STOP:
    case ASMER_SYSCALL_AUDIO_MUSIC_PAUSE:
      runtime->cpu.r[0] = 0u;
      break;
    case ASMER_SYSCALL_AUDIO_VOICE_STATE:
      if (runtime->cpu.r[0] < ASMER_APU_VOICES) {
        uint32_t base = 0x0D2100u + runtime->cpu.r[0] * 0x20u;
        uint32_t ctrl = 0u;
        uint32_t phase = 0u;
        uint32_t vol = 0u;
        asmer_runtime_read32(runtime, base, &ctrl);
        asmer_runtime_read32(runtime, base + 0x10u, &phase);
        asmer_runtime_read32(runtime, base + 0x08u, &vol);
        runtime->cpu.r[0] = ctrl & 1u;
        runtime->cpu.r[1] = phase;
        runtime->cpu.r[2] = vol;
      } else {
        runtime->cpu.r[0] = (uint32_t)ASMER_SYSCALL_ERR_INVALID;
      }
      break;
    case ASMER_SYSCALL_SAVE_INFO:
      runtime->cpu.r[0] = runtime->save_size;
      runtime->cpu.r[1] = runtime->save_schema;
      break;
    case ASMER_SYSCALL_SAVE_READ: {
      uint32_t offset = runtime->cpu.r[0];
      uint32_t dst = runtime->cpu.r[1];
      uint32_t count = runtime->cpu.r[2];
      uint32_t i;
      if (offset > runtime->save_size || count > runtime->save_size - offset) {
        runtime->cpu.r[0] = (uint32_t)ASMER_SYSCALL_ERR_LIMIT;
        break;
      }
      for (i = 0u; i < count; ++i) {
        if (asmer_runtime_write8(runtime, dst + i, runtime->memory[ASMER_CART_RAM_START + offset + i]) != ASMER_STATUS_OK) {
          return ASMER_STATUS_RUNTIME_FAULT;
        }
      }
      runtime->cpu.r[0] = count;
      break;
    }
    case ASMER_SYSCALL_SAVE_WRITE: {
      uint32_t offset = runtime->cpu.r[0];
      uint32_t src = runtime->cpu.r[1];
      uint32_t count = runtime->cpu.r[2];
      uint32_t i;
      if (offset > runtime->save_size || count > runtime->save_size - offset) {
        runtime->cpu.r[0] = (uint32_t)ASMER_SYSCALL_ERR_LIMIT;
        break;
      }
      for (i = 0u; i < count; ++i) {
        uint8_t value;
        if (asmer_runtime_read8(runtime, src + i, &value) != ASMER_STATUS_OK) {
          return ASMER_STATUS_RUNTIME_FAULT;
        }
        runtime->memory[ASMER_CART_RAM_START + offset + i] = value;
      }
      runtime->cpu.r[0] = count;
      break;
    }
    case ASMER_SYSCALL_SAVE_FLUSH:
      runtime->cpu.r[0] = 0u;
      break;
    case ASMER_SYSCALL_SAVE_CLEAR:
      if (runtime->save_size != 0u) {
        uint32_t i;
        for (i = 0u; i < runtime->save_size; ++i) {
          runtime->memory[ASMER_CART_RAM_START + i] = 0u;
        }
      }
      runtime->cpu.r[0] = 0u;
      break;
    case ASMER_SYSCALL_DEBUG_LOG:
    case ASMER_SYSCALL_DEBUG_MARKER_BEGIN:
    case ASMER_SYSCALL_DEBUG_MARKER_END:
    case ASMER_SYSCALL_DEBUG_ASSERT:
      runtime->cpu.r[0] = 0u;
      break;
    case ASMER_SYSCALL_DEBUG_BREAK:
      return fault(runtime, ASMER_FAULT_DEBUG_TRAP);
    default:
      runtime->cpu.r[0] = (uint32_t)ASMER_SYSCALL_ERR_UNSUPPORTED;
      break;
  }

  runtime->cpu.r[4] = before.r[4];
  runtime->cpu.r[5] = before.r[5];
  runtime->cpu.r[6] = before.r[6];
  runtime->cpu.r[7] = before.r[7];
  runtime->cpu.r[8] = before.r[8];
  runtime->cpu.r[9] = before.r[9];
  runtime->cpu.r[10] = before.r[10];
  runtime->cpu.r[11] = before.r[11];
  runtime->cpu.r[13] = before.r[13];
  runtime->cpu.r[15] = before.r[15];
  return ASMER_STATUS_OK;
}

asmer_status asmer_cpu_step(asmer_runtime *runtime) {
  uint32_t pc;
  uint32_t word;
  uint32_t opcode;
  uint32_t a;
  uint32_t b;
  uint32_t c;
  uint32_t k;
  uint32_t raw24;
  uint32_t next_pc;
  asmer_status status;

  if (runtime == 0) {
    return ASMER_STATUS_INVALID_ARGUMENT;
  }
  if (runtime->cpu.halted) {
    return ASMER_STATUS_OK;
  }

  pc = runtime->cpu.pc & ASMER_ADDRESS_MASK;
  status = read_instruction(runtime, pc, &word);
  if (status != ASMER_STATUS_OK) {
    return status;
  }

  opcode = (word >> 24) & 255u;
  a = (word >> 20) & 15u;
  b = (word >> 16) & 15u;
  c = (word >> 12) & 15u;
  k = word & 0xFFFu;
  raw24 = word & 0x00FFFFFFu;
  next_pc = (pc + 4u) & ASMER_ADDRESS_MASK;
  runtime->cpu.pc = next_pc;

  switch (opcode) {
    case ASMER_OPCODE_NOP:
      add_cycles(runtime, 1u);
      break;
    case ASMER_OPCODE_HALT:
      runtime->cpu.halted = 1u;
      add_cycles(runtime, 1u);
      break;
    case ASMER_OPCODE_WAIT:
      runtime->waiting = raw24 + 1u;
      add_cycles(runtime, 1u);
      break;
    case ASMER_OPCODE_TRAP:
      add_cycles(runtime, 1u);
      return fault(runtime, ASMER_FAULT_DEBUG_TRAP);
    case ASMER_OPCODE_SYS:
      status = do_syscall(runtime, raw24);
      if (status != ASMER_STATUS_OK) {
        return status;
      }
      add_cycles(runtime, 4u);
      break;
    case ASMER_OPCODE_EI:
      runtime->cpu.flags = (runtime->cpu.flags | ASMER_FLAG_I) & ASMER_FLAG_MASK;
      add_cycles(runtime, 1u);
      break;
    case ASMER_OPCODE_DI:
      runtime->cpu.flags = (runtime->cpu.flags & ~ASMER_FLAG_I) & ASMER_FLAG_MASK;
      add_cycles(runtime, 1u);
      break;
    case ASMER_OPCODE_IRET: {
      uint32_t restored_pc;
      uint32_t restored_flags;
      if (pop32(runtime, &restored_pc) != ASMER_STATUS_OK || pop32(runtime, &restored_flags) != ASMER_STATUS_OK) {
        return ASMER_STATUS_RUNTIME_FAULT;
      }
      runtime->cpu.pc = restored_pc & 0x00FFFFFCu;
      runtime->cpu.flags = restored_flags & ASMER_FLAG_MASK;
      add_cycles(runtime, 4u);
      break;
    }
    case ASMER_OPCODE_MOV:
      runtime->cpu.r[a] = runtime->cpu.r[b];
      set_logic_flags(runtime, runtime->cpu.r[a]);
      add_cycles(runtime, 1u);
      break;
    case ASMER_OPCODE_LDI: {
      uint32_t ext;
      status = read_instruction(runtime, next_pc, &ext);
      if (status != ASMER_STATUS_OK) {
        return status;
      }
      runtime->cpu.r[a] = ext;
      runtime->cpu.pc = (next_pc + 4u) & ASMER_ADDRESS_MASK;
      set_logic_flags(runtime, ext);
      add_cycles(runtime, 2u);
      break;
    }
    case ASMER_OPCODE_LDK:
      runtime->cpu.r[a] = (uint32_t)sign_extend12(k);
      set_logic_flags(runtime, runtime->cpu.r[a]);
      add_cycles(runtime, 1u);
      break;
    case ASMER_OPCODE_LEA:
      runtime->cpu.r[a] = runtime->cpu.r[b] + (uint32_t)sign_extend12(k);
      set_logic_flags(runtime, runtime->cpu.r[a]);
      add_cycles(runtime, 1u);
      break;
    case ASMER_OPCODE_LD8: {
      uint8_t value;
      status = asmer_runtime_read8(runtime, runtime->cpu.r[b] + (uint32_t)sign_extend12(k), &value);
      if (status != ASMER_STATUS_OK) {
        return status;
      }
      runtime->cpu.r[a] = value;
      set_logic_flags(runtime, runtime->cpu.r[a]);
      add_cycles(runtime, 2u);
      break;
    }
    case ASMER_OPCODE_LDS8: {
      uint8_t value;
      status = asmer_runtime_read8(runtime, runtime->cpu.r[b] + (uint32_t)sign_extend12(k), &value);
      if (status != ASMER_STATUS_OK) {
        return status;
      }
      runtime->cpu.r[a] = (value & 0x80u) ? (uint32_t)(0xFFFFFF00u | value) : value;
      set_logic_flags(runtime, runtime->cpu.r[a]);
      add_cycles(runtime, 2u);
      break;
    }
    case ASMER_OPCODE_LD16: {
      uint16_t value;
      status = asmer_runtime_read16(runtime, runtime->cpu.r[b] + (uint32_t)sign_extend12(k), &value);
      if (status != ASMER_STATUS_OK) {
        return status;
      }
      runtime->cpu.r[a] = value;
      set_logic_flags(runtime, runtime->cpu.r[a]);
      add_cycles(runtime, 2u);
      break;
    }
    case ASMER_OPCODE_LDS16: {
      uint16_t value;
      status = asmer_runtime_read16(runtime, runtime->cpu.r[b] + (uint32_t)sign_extend12(k), &value);
      if (status != ASMER_STATUS_OK) {
        return status;
      }
      runtime->cpu.r[a] = (value & 0x8000u) ? (uint32_t)(0xFFFF0000u | value) : value;
      set_logic_flags(runtime, runtime->cpu.r[a]);
      add_cycles(runtime, 2u);
      break;
    }
    case ASMER_OPCODE_LD32:
      status = asmer_runtime_read32(runtime, runtime->cpu.r[b] + (uint32_t)sign_extend12(k), &runtime->cpu.r[a]);
      if (status != ASMER_STATUS_OK) {
        return status;
      }
      set_logic_flags(runtime, runtime->cpu.r[a]);
      add_cycles(runtime, 2u);
      break;
    case ASMER_OPCODE_ST8:
      status = asmer_runtime_write8(runtime, runtime->cpu.r[a] + (uint32_t)sign_extend12(k), (uint8_t)(runtime->cpu.r[b] & 255u));
      if (status != ASMER_STATUS_OK) {
        return status;
      }
      add_cycles(runtime, 2u);
      break;
    case ASMER_OPCODE_ST16:
      status = asmer_runtime_write16(runtime, runtime->cpu.r[a] + (uint32_t)sign_extend12(k), (uint16_t)(runtime->cpu.r[b] & 65535u));
      if (status != ASMER_STATUS_OK) {
        return status;
      }
      add_cycles(runtime, 2u);
      break;
    case ASMER_OPCODE_ST32:
      status = asmer_runtime_write32(runtime, runtime->cpu.r[a] + (uint32_t)sign_extend12(k), runtime->cpu.r[b]);
      if (status != ASMER_STATUS_OK) {
        return status;
      }
      add_cycles(runtime, 2u);
      break;
    case ASMER_OPCODE_ADD: {
      uint32_t result = runtime->cpu.r[b] + runtime->cpu.r[c];
      runtime->cpu.r[a] = result;
      set_add_flags(runtime, runtime->cpu.r[b], runtime->cpu.r[c], result);
      add_cycles(runtime, 1u);
      break;
    }
    case ASMER_OPCODE_ADDI: {
      uint32_t rhs = (uint32_t)sign_extend12(k);
      uint32_t result = runtime->cpu.r[b] + rhs;
      runtime->cpu.r[a] = result;
      set_add_flags(runtime, runtime->cpu.r[b], rhs, result);
      add_cycles(runtime, 1u);
      break;
    }
    case ASMER_OPCODE_SUB: {
      uint32_t result = runtime->cpu.r[b] - runtime->cpu.r[c];
      runtime->cpu.r[a] = result;
      set_sub_flags(runtime, runtime->cpu.r[b], runtime->cpu.r[c], result);
      add_cycles(runtime, 1u);
      break;
    }
    case ASMER_OPCODE_SUBI: {
      uint32_t rhs = (uint32_t)sign_extend12(k);
      uint32_t result = runtime->cpu.r[b] - rhs;
      runtime->cpu.r[a] = result;
      set_sub_flags(runtime, runtime->cpu.r[b], rhs, result);
      add_cycles(runtime, 1u);
      break;
    }
    case ASMER_OPCODE_MUL:
      runtime->cpu.r[a] = (uint32_t)((uint64_t)runtime->cpu.r[b] * (uint64_t)runtime->cpu.r[c]);
      set_logic_flags(runtime, runtime->cpu.r[a]);
      add_cycles(runtime, 3u);
      break;
    case ASMER_OPCODE_DIV: {
      int32_t lhs = (int32_t)runtime->cpu.r[b];
      int32_t rhs = (int32_t)runtime->cpu.r[c];
      if (rhs == 0) {
        add_cycles(runtime, 12u);
        return fault(runtime, ASMER_FAULT_DIVIDE_BY_ZERO);
      }
      if (lhs == INT32_MIN && rhs == -1) {
        add_cycles(runtime, 12u);
        return fault(runtime, ASMER_FAULT_ARITHMETIC_OVERFLOW);
      }
      runtime->cpu.r[a] = (uint32_t)(lhs / rhs);
      set_logic_flags(runtime, runtime->cpu.r[a]);
      add_cycles(runtime, 12u);
      break;
    }
    case ASMER_OPCODE_MOD: {
      int32_t lhs = (int32_t)runtime->cpu.r[b];
      int32_t rhs = (int32_t)runtime->cpu.r[c];
      if (rhs == 0) {
        add_cycles(runtime, 12u);
        return fault(runtime, ASMER_FAULT_DIVIDE_BY_ZERO);
      }
      if (lhs == INT32_MIN && rhs == -1) {
        add_cycles(runtime, 12u);
        return fault(runtime, ASMER_FAULT_ARITHMETIC_OVERFLOW);
      }
      runtime->cpu.r[a] = (uint32_t)(lhs % rhs);
      set_logic_flags(runtime, runtime->cpu.r[a]);
      add_cycles(runtime, 12u);
      break;
    }
    case ASMER_OPCODE_NEG:
      runtime->cpu.r[a] = 0u - runtime->cpu.r[b];
      set_sub_flags(runtime, 0u, runtime->cpu.r[b], runtime->cpu.r[a]);
      add_cycles(runtime, 1u);
      break;
    case ASMER_OPCODE_AND:
      runtime->cpu.r[a] = runtime->cpu.r[b] & runtime->cpu.r[c];
      set_logic_flags(runtime, runtime->cpu.r[a]);
      add_cycles(runtime, 1u);
      break;
    case ASMER_OPCODE_OR:
      runtime->cpu.r[a] = runtime->cpu.r[b] | runtime->cpu.r[c];
      set_logic_flags(runtime, runtime->cpu.r[a]);
      add_cycles(runtime, 1u);
      break;
    case ASMER_OPCODE_XOR:
      runtime->cpu.r[a] = runtime->cpu.r[b] ^ runtime->cpu.r[c];
      set_logic_flags(runtime, runtime->cpu.r[a]);
      add_cycles(runtime, 1u);
      break;
    case ASMER_OPCODE_NOT:
      runtime->cpu.r[a] = ~runtime->cpu.r[b];
      set_logic_flags(runtime, runtime->cpu.r[a]);
      add_cycles(runtime, 1u);
      break;
    case ASMER_OPCODE_SHL:
      runtime->cpu.r[a] = runtime->cpu.r[b] << (runtime->cpu.r[c] & 31u);
      set_logic_flags(runtime, runtime->cpu.r[a]);
      add_cycles(runtime, 1u);
      break;
    case ASMER_OPCODE_SHR:
      runtime->cpu.r[a] = runtime->cpu.r[b] >> (runtime->cpu.r[c] & 31u);
      set_logic_flags(runtime, runtime->cpu.r[a]);
      add_cycles(runtime, 1u);
      break;
    case ASMER_OPCODE_SAR:
      runtime->cpu.r[a] = sar32(runtime->cpu.r[b], runtime->cpu.r[c]);
      set_logic_flags(runtime, runtime->cpu.r[a]);
      add_cycles(runtime, 1u);
      break;
    case ASMER_OPCODE_SHLI:
      runtime->cpu.r[a] = runtime->cpu.r[b] << ((uint32_t)sign_extend12(k) & 31u);
      set_logic_flags(runtime, runtime->cpu.r[a]);
      add_cycles(runtime, 1u);
      break;
    case ASMER_OPCODE_SHRI:
      runtime->cpu.r[a] = runtime->cpu.r[b] >> ((uint32_t)sign_extend12(k) & 31u);
      set_logic_flags(runtime, runtime->cpu.r[a]);
      add_cycles(runtime, 1u);
      break;
    case ASMER_OPCODE_SARI:
      runtime->cpu.r[a] = sar32(runtime->cpu.r[b], (uint32_t)sign_extend12(k));
      set_logic_flags(runtime, runtime->cpu.r[a]);
      add_cycles(runtime, 1u);
      break;
    case ASMER_OPCODE_ROL: {
      uint32_t amount = runtime->cpu.r[c] & 31u;
      runtime->cpu.r[a] = amount == 0u ? runtime->cpu.r[b] : ((runtime->cpu.r[b] << amount) | (runtime->cpu.r[b] >> (32u - amount)));
      set_logic_flags(runtime, runtime->cpu.r[a]);
      add_cycles(runtime, 1u);
      break;
    }
    case ASMER_OPCODE_ROR: {
      uint32_t amount = runtime->cpu.r[c] & 31u;
      runtime->cpu.r[a] = amount == 0u ? runtime->cpu.r[b] : ((runtime->cpu.r[b] >> amount) | (runtime->cpu.r[b] << (32u - amount)));
      set_logic_flags(runtime, runtime->cpu.r[a]);
      add_cycles(runtime, 1u);
      break;
    }
    case ASMER_OPCODE_CMP: {
      uint32_t result = runtime->cpu.r[a] - runtime->cpu.r[b];
      set_sub_flags(runtime, runtime->cpu.r[a], runtime->cpu.r[b], result);
      add_cycles(runtime, 1u);
      break;
    }
    case ASMER_OPCODE_CMPI: {
      uint32_t rhs = (uint32_t)sign_extend12(k);
      uint32_t result = runtime->cpu.r[a] - rhs;
      set_sub_flags(runtime, runtime->cpu.r[a], rhs, result);
      add_cycles(runtime, 1u);
      break;
    }
    case ASMER_OPCODE_TEST:
      set_logic_flags(runtime, runtime->cpu.r[a] & runtime->cpu.r[b]);
      add_cycles(runtime, 1u);
      break;
    case ASMER_OPCODE_JMP:
      runtime->cpu.pc = branch_target(pc, raw24);
      add_cycles(runtime, 2u);
      break;
    case ASMER_OPCODE_BEQ:
    case ASMER_OPCODE_BNE:
    case ASMER_OPCODE_BLT:
    case ASMER_OPCODE_BLE:
    case ASMER_OPCODE_BGT:
    case ASMER_OPCODE_BGE:
    case ASMER_OPCODE_BCS:
    case ASMER_OPCODE_BCC: {
      uint32_t flags = runtime->cpu.flags;
      uint32_t take = 0u;
      if (opcode == ASMER_OPCODE_BEQ) take = (flags & ASMER_FLAG_Z) != 0u;
      else if (opcode == ASMER_OPCODE_BNE) take = (flags & ASMER_FLAG_Z) == 0u;
      else if (opcode == ASMER_OPCODE_BLT) take = ((flags ^ (flags >> 2)) & ASMER_FLAG_N) != 0u;
      else if (opcode == ASMER_OPCODE_BLE) take = ((flags & ASMER_FLAG_Z) != 0u) || (((flags ^ (flags >> 2)) & ASMER_FLAG_N) != 0u);
      else if (opcode == ASMER_OPCODE_BGT) take = ((flags & ASMER_FLAG_Z) == 0u) && (((flags ^ (flags >> 2)) & ASMER_FLAG_N) == 0u);
      else if (opcode == ASMER_OPCODE_BGE) take = ((flags ^ (flags >> 2)) & ASMER_FLAG_N) == 0u;
      else if (opcode == ASMER_OPCODE_BCS) take = (flags & ASMER_FLAG_C) != 0u;
      else if (opcode == ASMER_OPCODE_BCC) take = (flags & ASMER_FLAG_C) == 0u;
      if (take) {
        runtime->cpu.pc = branch_target(pc, raw24);
        add_cycles(runtime, 2u);
      } else {
        add_cycles(runtime, 1u);
      }
      break;
    }
    case ASMER_OPCODE_CALL:
      runtime->cpu.r[14] = next_pc;
      runtime->cpu.pc = branch_target(pc, raw24);
      add_cycles(runtime, 4u);
      break;
    case ASMER_OPCODE_CALLR:
      runtime->cpu.r[14] = next_pc;
      runtime->cpu.pc = runtime->cpu.r[a] & 0x00FFFFFCu;
      add_cycles(runtime, 4u);
      break;
    case ASMER_OPCODE_RET:
      runtime->cpu.pc = runtime->cpu.r[14] & 0x00FFFFFCu;
      add_cycles(runtime, 4u);
      break;
    case ASMER_OPCODE_TAIL:
      runtime->cpu.pc = runtime->cpu.r[a] & 0x00FFFFFCu;
      add_cycles(runtime, 2u);
      break;
    case ASMER_OPCODE_PUSH:
      status = push32(runtime, runtime->cpu.r[a]);
      if (status != ASMER_STATUS_OK) {
        return status;
      }
      add_cycles(runtime, 2u);
      break;
    case ASMER_OPCODE_POP:
      status = pop32(runtime, &runtime->cpu.r[a]);
      if (status != ASMER_STATUS_OK) {
        return status;
      }
      set_logic_flags(runtime, runtime->cpu.r[a]);
      add_cycles(runtime, 2u);
      break;
    case ASMER_OPCODE_ENTER:
      status = push32(runtime, runtime->cpu.r[13]);
      if (status != ASMER_STATUS_OK) {
        return status;
      }
      runtime->cpu.r[13] = runtime->cpu.r[15];
      runtime->cpu.r[15] = (runtime->cpu.r[15] - (uint32_t)sign_extend12(k)) & ASMER_ADDRESS_MASK;
      add_cycles(runtime, 4u);
      break;
    case ASMER_OPCODE_LEAVE:
      runtime->cpu.r[15] = runtime->cpu.r[13];
      status = pop32(runtime, &runtime->cpu.r[13]);
      if (status != ASMER_STATUS_OK) {
        return status;
      }
      add_cycles(runtime, 4u);
      break;
    case ASMER_OPCODE_FMUL: {
      int64_t product = (int64_t)(int32_t)runtime->cpu.r[b] * (int64_t)(int32_t)runtime->cpu.r[c];
      runtime->cpu.r[a] = (uint32_t)sar64(product, 16u);
      set_logic_flags(runtime, runtime->cpu.r[a]);
      add_cycles(runtime, 5u);
      break;
    }
    case ASMER_OPCODE_FDIV: {
      int32_t denom = (int32_t)runtime->cpu.r[c];
      int64_t numer;
      if (denom == 0) {
        add_cycles(runtime, 16u);
        return fault(runtime, ASMER_FAULT_DIVIDE_BY_ZERO);
      }
      numer = (int64_t)(int32_t)runtime->cpu.r[b] * 65536;
      runtime->cpu.r[a] = (uint32_t)(numer / denom);
      set_logic_flags(runtime, runtime->cpu.r[a]);
      add_cycles(runtime, 16u);
      break;
    }
    case ASMER_OPCODE_FFLOOR:
    {
      int64_t value = (int64_t)(int32_t)runtime->cpu.r[b];
      int32_t whole = (int32_t)(value / 65536);
      if (value < 0 && (value % 65536) != 0) {
        whole -= 1;
      }
      runtime->cpu.r[a] = (uint32_t)whole;
      set_logic_flags(runtime, runtime->cpu.r[a]);
      add_cycles(runtime, 1u);
      break;
    }
    case ASMER_OPCODE_FCEIL: {
      int32_t value = (int32_t)runtime->cpu.r[b];
      int32_t whole = value / 65536;
      if (value > 0 && (value & 0xFFFF) != 0) {
        whole += 1;
      }
      runtime->cpu.r[a] = (uint32_t)whole;
      set_logic_flags(runtime, runtime->cpu.r[a]);
      add_cycles(runtime, 1u);
      break;
    }
    case ASMER_OPCODE_IN:
      status = asmer_runtime_read32(runtime, runtime->cpu.r[b] + (uint32_t)sign_extend12(k), &runtime->cpu.r[a]);
      if (status != ASMER_STATUS_OK) {
        return status;
      }
      set_logic_flags(runtime, runtime->cpu.r[a]);
      add_cycles(runtime, 3u);
      break;
    case ASMER_OPCODE_OUT:
      status = asmer_runtime_write32(runtime, runtime->cpu.r[a] + (uint32_t)sign_extend12(k), runtime->cpu.r[b]);
      if (status != ASMER_STATUS_OK) {
        return status;
      }
      add_cycles(runtime, 3u);
      break;
    case ASMER_OPCODE_DMA:
      runtime->cpu.r[0] = (uint32_t)ASMER_SYSCALL_ERR_UNSUPPORTED;
      add_cycles(runtime, 4u);
      break;
    default:
      add_cycles(runtime, 1u);
      return fault(runtime, ASMER_FAULT_INVALID_OPCODE);
  }

  runtime->cpu.flags &= ASMER_FLAG_MASK;
  return ASMER_STATUS_OK;
}
