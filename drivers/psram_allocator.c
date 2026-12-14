#include "psram_allocator.h"
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pico/stdlib.h"
#include "hardware/sync.h"
#include "frank/platform.h"

static spin_lock_t *psram_lock = NULL;

// The arena: one block of frank-sdk's PSRAM heap, all of the PSRAM but
// ARENA_LEAVE for the firmware's other large mallocs (frank-sdk gives blocks
// over 14 KB from PSRAM). Taken at the first allocation.
#define ARENA_LEAVE (512 * 1024)
static uint8_t *psram_start;
static size_t psram_size;
#define PSRAM_BASE ((uintptr_t)psram_start)
#define PSRAM_SIZE psram_size

static void arena_init(void) {
    if (psram_start) return;
    size_t n = frank_psram_size();
    n = n > ARENA_LEAVE ? n - ARENA_LEAVE : 0;
    for (; n >= 2 * 1024 * 1024; n -= 64 * 1024) {
        psram_start = frank_psram_malloc(n);
        if (psram_start) break;
    }
    psram_size = psram_start ? n : 0;
    printf("PSRAM arena: %u KB at %p\n", (unsigned)(psram_size / 1024), psram_start);
}
// 512 KB at the beginning, not the bump allocator's: the old scratch
// buffers' (psram_get_scratch_*, psram_get_file_buffer, used by nothing
// now) and the reserve: the game block put aside while the menus are shown
// (src/idt_mem.c)
#define SCRATCH_SIZE (512 * 1024)
static size_t psram_offset = SCRATCH_SIZE;

// Temp allocator support
// Some MIDI files exceed available temp memory - game continues without music
#define TEMP_SIZE (1 * 1024 * 1024) // 1MB for temp (music)
#define PERM_SIZE (PSRAM_SIZE - TEMP_SIZE) // the rest for permanent
static size_t psram_temp_offset = 0;
static int psram_temp_mode = 0;
static int psram_sram_mode = 0; // Force SRAM allocation (proper malloc/free)
static size_t psram_session_mark = 0; // Save point for game session memory

void psram_set_temp_mode(int enable) {
    if (!psram_lock) {
        int lock_num = spin_lock_claim_unused(true);
        psram_lock = spin_lock_instance(lock_num);
    }
    uint32_t save = save_and_disable_interrupts();
    spin_lock_blocking(psram_lock);
    psram_temp_mode = enable;
    spin_unlock(psram_lock, save);
}

void psram_set_sram_mode(int enable) {
    psram_sram_mode = enable;
}

void psram_reset_temp(void) {
    if (!psram_lock) {
        int lock_num = spin_lock_claim_unused(true);
        psram_lock = spin_lock_instance(lock_num);
    }
    uint32_t save = save_and_disable_interrupts();
    spin_lock_blocking(psram_lock);
    psram_temp_offset = 0;
    spin_unlock(psram_lock, save);
}

size_t psram_get_temp_offset(void) {
    return psram_temp_offset;
}

void psram_set_temp_offset(size_t offset) {
    if (!psram_lock) {
        int lock_num = spin_lock_claim_unused(true);
        psram_lock = spin_lock_instance(lock_num);
    }
    uint32_t save = save_and_disable_interrupts();
    spin_lock_blocking(psram_lock);
    psram_temp_offset = offset;
    spin_unlock(psram_lock, save);
}

void *psram_malloc(size_t size) {
    // If SRAM mode is enabled, use regular malloc (for peels that need proper free)
    if (psram_sram_mode) {
        return malloc(size);
    }
    arena_init();
    if (!psram_size) return malloc(size);  // no PSRAM: whatever the heap has

    if (!psram_lock) {
        int lock_num = spin_lock_claim_unused(true);
        psram_lock = spin_lock_instance(lock_num);
    }

    uint32_t save = save_and_disable_interrupts();
    spin_lock_blocking(psram_lock);
    
    // Align to 4 bytes
    size = (size + 3) & ~3;
    
    // Add header for size tracking (needed for realloc)
    size_t total_size = size + sizeof(size_t);

    if (psram_temp_mode) {
        if (psram_temp_offset + total_size > TEMP_SIZE) {
            printf("PSRAM Temp OOM! Req %d, free %d\n", (int)size, (int)(TEMP_SIZE - psram_temp_offset));
            spin_unlock(psram_lock, save);
            return NULL;
        }
        size_t *header = (size_t *)(psram_start + PERM_SIZE + psram_temp_offset);
        *header = size;
        void *ptr = (void *)(header + 1);
        psram_temp_offset += total_size;
        spin_unlock(psram_lock, save);
        return ptr;
    } else {
        if (psram_offset + total_size > PERM_SIZE) {
            printf("PSRAM Perm OOM! Req %d, free %d\n", (int)size, (int)(PERM_SIZE - psram_offset));
            spin_unlock(psram_lock, save);
            return NULL;
        }
        
        size_t *header = (size_t *)(psram_start + psram_offset);
        *header = size;
        
        void *ptr = (void *)(header + 1);
        // printf("psram_malloc(%d) -> %p (offset %d) Total Perm: %d\n", (int)size, ptr, (int)psram_offset, (int)(psram_offset + total_size));
        psram_offset += total_size;
        spin_unlock(psram_lock, save);
        return ptr;
    }
}

void *psram_realloc(void *ptr, size_t new_size) {
    if (ptr == NULL) return psram_malloc(new_size);
    if (new_size == 0) { psram_free(ptr); return NULL; }

    if (psram_size && (uintptr_t)ptr >= PSRAM_BASE && (uintptr_t)ptr < (PSRAM_BASE + PSRAM_SIZE)) {
        // It's in PSRAM
        size_t *header = (size_t *)ptr - 1;
        size_t old_size = *header;

        if (new_size <= old_size) {
            return ptr; // Shrink or same size: do nothing
        }

        // We need to allocate new memory, which requires locking
        // psram_malloc handles locking internally, so we are safe there.
        void *new_ptr = psram_malloc(new_size);
        if (new_ptr) {
            // memcpy is safe as long as we own the pointers
            memcpy(new_ptr, ptr, old_size);
            // psram_free(ptr); // No-op for bump allocator
        }
        return new_ptr;
    }

    // Fallback for SRAM pointers
    return realloc(ptr, new_size);
}

void *psram_get_scratch_1(size_t size) {
    arena_init();
    if (size > 128 * 1024 || !psram_size) return NULL;
    return psram_start;
}

void *psram_get_scratch_2(size_t size) {
    arena_init();
    if (size > 128 * 1024 || !psram_size) return NULL;
    return psram_start + (128 * 1024);
}

void *psram_get_file_buffer(size_t size) {
    arena_init();
    if (!psram_size) return NULL;
    if (size > 256 * 1024) {
        printf("PSRAM File Buffer too small! Req: %d\n", (int)size);
        return NULL;
    }
    return psram_start + (256 * 1024);
}


// "~C pmem~": what the bump allocator has given
static void cmd_pmem(const char *a) {
    (void)a;
    printf("pmem: arena %u KB: reserve %u KB, permanent %u of %u KB used, temporary (music) %u of %u KB\n",
           (unsigned)(psram_size / 1024), (unsigned)(SCRATCH_SIZE / 1024), (unsigned)(psram_offset / 1024),
           (unsigned)(PERM_SIZE / 1024), (unsigned)(psram_temp_offset / 1024), (unsigned)(TEMP_SIZE / 1024));
}

void psram_add_command(void) { frank_console_add("pmem", cmd_pmem, "the PSRAM arena: reserve, permanent, music"); }

void *psram_get_reserve(size_t size) {
    arena_init();
    if (!psram_size || size > SCRATCH_SIZE) return NULL;
    return psram_start;
}

void psram_free(void *ptr) {
    if (psram_size && (uintptr_t)ptr >= PSRAM_BASE && (uintptr_t)ptr < PSRAM_BASE + PSRAM_SIZE) {
        // It's in PSRAM, do nothing (bump allocator)
        return;
    }
    // It's not in PSRAM, assume it's from malloc
    free(ptr);
}

void psram_reset(void) {
    psram_offset = SCRATCH_SIZE; // Reset to after scratch area
    psram_temp_offset = 0;
    psram_session_mark = 0;
}

void psram_mark_session(void) {
    psram_session_mark = psram_offset;
    printf("PSRAM: Session marked at offset %d (%.2f MB used)\n", 
           (int)psram_session_mark, psram_session_mark / (1024.0 * 1024.0));
}

void psram_restore_session(void) {
    if (psram_session_mark == 0) {
        printf("PSRAM: Warning - no session mark set, cannot restore\n");
        return;
    }
    size_t freed = psram_offset - psram_session_mark;
    psram_offset = psram_session_mark;
    psram_temp_offset = 0;
    printf("PSRAM: Session restored to offset %d (freed %.2f MB)\n",
           (int)psram_offset, freed / (1024.0 * 1024.0));
}
