/**
 * @file npu_task.c
 * @brief Thread d'inférence NPU avec intégration TCP
 */

#include "npu_task.h"
#include "tcp_protocol.h"
#include "main.h"
#include "cmsis_os2.h"
#include <stdio.h>
#include <string.h>

/* ==================== CONFIGURATION ==================== */
#define NPU_STACK_SIZE      4096    /* 16 Ko pour le NPU */
#define NPU_PRIORITY        osPriorityAboveNormal

/* ==================== VARIABLES ==================== */
static NPU_ResultCallback_t result_cb = NULL;
static volatile bool inference_pending = false;
static osSemaphoreId_t inference_sem;

/* ==================== RÉSULTAT INFÉRENCE ==================== */
static void on_inference_complete(uint8_t class_id, float confidence) {
    char json[128];
    snprintf(json, sizeof(json), 
             "{\"class\":%d,\"confidence\":%.2f,\"status\":\"ok\"}", 
             class_id, confidence);
    
    /* Envoie le résultat via TCP */
    TCP_SendTelemetry(json);
    
    /* Callback utilisateur */
    if (result_cb) {
        result_cb(class_id, confidence);
    }
    
    /* Libère le sémaphore */
    osSemaphoreRelease(inference_sem);
}

/* ==================== THREAD NPU ==================== */
static void npu_task(void* pvParameters) {
    printf("[NPU] Démarrage thread NPU...\r\n");
    
    /* Initialise le sémaphore */
    inference_sem = osSemaphoreNew(1, 0, NULL);
    if (inference_sem == NULL) {
        printf("[-] Erreur création sémaphore NPU\r\n");
        return;
    }
    
    /* Initialise le NPU (à adapter selon ton modèle) */
    // ai_initialize();
    printf("[NPU] NPU initialisé\r\n");
    
    while (1) {
        /* Attend une demande d'inférence */
        if (inference_pending) {
            printf("[NPU] Lancement inférence...\r\n");
            
            /* === TON CODE NPU ICI === */
            // ai_run();
            // uint8_t class_id = get_result_class();
            // float confidence = get_result_confidence();
            
            /* Exemple de résultat */
            uint8_t class_id = 2;      /* Classe détectée */
            float confidence = 0.95f;  /* Confiance */
            
            /* Traite le résultat */
            on_inference_complete(class_id, confidence);
            
            inference_pending = false;
            printf("[NPU] Inférence terminée\r\n");
        }
        
        osDelay(100);  /* Poll toutes les 100ms */
    }
}

/* ==================== INTERFACE PUBLIQUE ==================== */
void NPU_Task_Init(void) {
    osThreadAttr_t attr;
    
    attr.name = "NPU_TASK";
    attr.attr_bits = 0;
    attr.cb_mem = NULL;
    attr.cb_size = 0;
    attr.stack_mem = NULL;
    attr.stack_size = NPU_STACK_SIZE * 4;
    attr.priority = NPU_PRIORITY;
    
    if (osThreadNew(npu_task, NULL, &attr) == NULL) {
        printf("[-] Erreur création thread NPU\r\n");
    }
    
    printf("[NPU] Thread créé\r\n");
}

void NPU_TriggerInference(void) {
    inference_pending = true;
}

void NPU_RegisterCallback(NPU_ResultCallback_t cb) {
    result_cb = cb;
}

/* ==================== CALLBACK COMMANDE TCP ==================== */
/* Cette fonction est appelée quand le serveur envoie CMD_INFER */
static void on_tcp_infer_command(uint8_t* payload, uint16_t len) {
    /* Optionnel: parser les paramètres de la commande */
    // Ex: {"mode": "fast", "samples": 10}
    
    /* Déclenche l'inférence */
    NPU_TriggerInference();
}

/* ==================== INITIALISATION COMPLÈTE ==================== */
void NPU_TCP_Init(void) {
    /* Initialise le thread NPU */
    NPU_Task_Init();
    
    /* Enregistre le callback pour les commandes TCP */
    TCP_RegisterCallbacks(on_tcp_infer_command, NULL, NULL);
}
