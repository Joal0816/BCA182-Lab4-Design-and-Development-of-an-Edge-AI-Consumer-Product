#ifndef PARCELSENSE_APP_TASKS_H
#define PARCELSENSE_APP_TASKS_H
#include "FreeRTOS.h"
#include "task.h"
#include "foundation.h"
#include "log_buffer.h"
#include "hardware/module_diagnostics.h"

typedef struct {
    uint32_t completed_results;
    uint32_t minimum_free_heap;
    uint32_t stack_free_words[5]; /* Inference, Feedback, Board, Capture, Diagnostic */
    uint32_t inference_count;
    uint32_t inference_last_us;
    uint32_t inference_max_us;
    uint32_t inference_total_us;
    FoundationResult latest_result;
} DiagnosticSnapshot;

extern LogBuffer g_log_buffer;
extern volatile DiagnosticSnapshot g_diagnostics;
extern ModuleDiagnosticRegistry g_module_diagnostics;
void app_tasks_start(void);
#endif
