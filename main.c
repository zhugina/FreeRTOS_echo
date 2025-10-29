#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>

#include "echo.h"

/* Заголовочные файлы FreeRTOS */
#include "FreeRTOS.h"
#include "FreeRTOSConfig.h"
#include "task.h"
#include "semphr.h"
#include "timers.h"

/* Размер стека для задач */
#define THREAD_STACKSIZE 4096

/*-----------------------------------------------------------------------------*/

/* Главная задача приложения */
static void main_thread(void *arg)
{
    /* Вывод сообщения о запуске */
    printf("Starting Echo Server with FreeRTOS...\n");
    
    /* Задержка для обеспечения времени на инициализацию системы */
    vTaskDelay(pdMS_TO_TICKS(1000));
    
    /* Запуск echo сервера */
    /* Вывод заголовка приложения */
    print_echo_app_header();
    printf("\n");
    
    /* Создание задачи для echo сервера */
    xTaskCreate(echo_application_thread,  /* Функция задачи */
               "echo_server",             /* Имя задачи для отладки */
               THREAD_STACKSIZE * 2,      /* Размер стека (увеличенный для сервера) */
               NULL,                      /* Параметры задачи */
               tskIDLE_PRIORITY + 1,      /* Приоритет (выше idle) */
               NULL);                     /* Дескриптор задачи */
    
    /* Удаление текущей задачи, так как ее работа завершена */
    vTaskDelete(NULL);
}

/*-----------------------------------------------------------------------------*/

/* Точка входа в программу*/
int main(void)
{
    /* Вывод заголовка приложения */
    printf("=== FreeRTOS Echo Server ===\n");
    
    /* Создание главной задачи приложения */
    xTaskCreate(main_thread,              /* Функция задачи */
               "main",                    /* Имя задачи для отладки */
               THREAD_STACKSIZE,          /* Размер стека */
               NULL,                      /* Параметры задачи */
               tskIDLE_PRIORITY + 2,      /* Приоритет (выше чем у echo сервера) */
               NULL);                     /* Дескриптор задачи */
    
    /* Запуск планировщика FreeRTOS - передача управления ОС */
    vTaskStartScheduler();
    
    /* 
     * Сюда программа не должна попасть, так как планировщик 
     * берет на себя управление и работает бесконечно
     */
    while(1) {
        /* Аварийное сообщение - признак неправильной конфигурации FreeRTOS */
        printf("ERROR: Should not reach here!\n");
        sleep(1);
    }
    
    return 0;
}

/*-----------------------------------------------------------------------------*/