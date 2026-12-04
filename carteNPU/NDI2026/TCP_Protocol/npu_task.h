/**
 * @file npu_task.h
 * @brief Thread d'inférence NPU
 */

#ifndef __NPU_TASK_H__
#define __NPU_TASK_H__

#include <stdint.h>

/* Interface publique */
void NPU_Task_Init(void);
void NPU_TriggerInference(void);

/* Callback appelé quand l'inférence est terminée */
typedef void (*NPU_ResultCallback_t)(uint8_t class_id, float confidence);
void NPU_RegisterCallback(NPU_ResultCallback_t cb);

#endif /* __NPU_TASK_H__ */
