/* Стандартные заголовочные файлы для ввода-вывода, работы со строками и системных вызовов */
#include <stdio.h>
#include <string.h>
#include <unistd.h>

/* Заголовочные файлы для работы с сокетами и сетью */
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>

/* Заголовочные файлы FreeRTOS для многозадачности */
#include "FreeRTOS.h"
#include "task.h"
#include "timers.h"

/* Конфигурационные константы */
#define THREAD_STACKSIZE 2048        /* Размер стека для задач обработки соединений */
#define ECHO_PORT 8080               /* Порт для прослушивания echo-сервера */
#define MAX_CONNECTIONS 8            /* Максимальное количество одновременных подключений */

/* Глобальный массив для отслеживания активных соединений */
int active_connections[MAX_CONNECTIONS];

/*-----------------------------------------------------------------------------*/

/* Функция вывода заголовка приложения echo-сервера*/
void print_echo_app_header()
{
    printf("Echo Server Started on port %d\n", ECHO_PORT);
    printf("Connect using: telnet localhost %d\n", ECHO_PORT);
}

/*-----------------------------------------------------------------------------*/

/* Функция обработки отдельного echo-запроса в отдельной задаче*/
void process_echo_request(void *p)
{
    /* Приведение параметра к дескриптору сокета */
    int sd = (int)(intptr_t)p;
    
    /* Буфер для приема данных */
    int RECV_BUF_SIZE = 1024;
    char recv_buf[RECV_BUF_SIZE];
    int n, nwrote;

    printf("Processing echo request on socket: %d\n", sd);

    /* Бесконечный цикл обработки данных от клиента */
    while (1) {
        /* Прием данных от клиента */
        n = recv(sd, recv_buf, RECV_BUF_SIZE - 1, 0);
        
        /* Обработка ошибок приема */
        if (n < 0) {
            /* Игнорируем временные ошибки (прерванный системный вызов, неблокирующий режим) */
            if (errno == EINTR || errno == EAGAIN || errno == EWOULDBLOCK) {
                vTaskDelay(pdMS_TO_TICKS(10));  /* Короткая задержка перед повторной попыткой */
                continue;
            }
            printf("Error reading from socket %d: %s\n", sd, strerror(errno));
            break;
        }

        /* Клиент закрыл соединение */
        if (n == 0) {
            printf("Client closed connection, socket: %d\n", sd);
            break;
        }

        /* Добавляем нулевой терминатор для безопасной работы со строкой */
        recv_buf[n] = '\0';

        /* 
         * Обрезаем символы новой строки для красивого вывода в лог
         * Обрабатываем как \r\n (Windows) так и \n (Unix) окончания строк
         */
        if (n > 0 && recv_buf[n-1] == '\n') {
            recv_buf[n-1] = '\0';
            if (n > 1 && recv_buf[n-2] == '\r') {
                recv_buf[n-2] = '\0';
            }
        }

        /* Проверка команды выхода от клиента */
        if (strncmp(recv_buf, "quit", 4) == 0) {
            printf("Quit command received, closing socket %d\n", sd);
            break;
        }

        /* Логирование полученных данных */
        printf("Received from socket %d: '%s' (%d bytes)\n", sd, recv_buf, n);

        /* Восстанавливаем символы новой строки для корректной отправки обратно клиенту */
        if (n > 0) {
            if (recv_buf[n-1] == '\0') {
                recv_buf[n-1] = '\n';
                if (n > 1 && recv_buf[n-2] == '\0') {
                    recv_buf[n-2] = '\r';
                }
            }
        }

        /* Отправка эхо-ответа клиенту */
        nwrote = send(sd, recv_buf, n, 0);
        if (nwrote < 0) {
            /* Игнорируем прерванный системный вызов */
            if (errno == EINTR) {
                continue;
            }
            printf("Error sending to socket %d: %s\n", sd, strerror(errno));
            break;
        }
        printf("Echoed %d bytes back to socket %d\n", nwrote, sd);
    }

    /* Закрытие сокета соединения */
    close(sd);
    
    /* Освобождение слота в массиве активных соединений */
    for (int i = 0; i < MAX_CONNECTIONS; i++) {
        if (active_connections[i] == sd) {
            active_connections[i] = -1;  /* Помечаем слот как свободный */
            break;
        }
    }
    
    printf("Connection closed, socket: %d\n", sd);
    
    /* Удаление текущей задачи, так как обработка соединения завершена */
    vTaskDelete(NULL);
}

/*-----------------------------------------------------------------------------*/

/* Основная функция echo-сервера, работающая в отдельной задаче*/
void echo_application_thread(void *arg)
{
    int sock;                           /* Дескриптор серверного сокета */
    socklen_t size;                     /* Размер структуры адреса */
    struct sockaddr_in address, remote; /* Структуры для серверного и клиентского адресов */
    int opt = 1;                        /* Опция для setsockopt */

    /* Инициализация массива активных соединений */
    for (int i = 0; i < MAX_CONNECTIONS; i++) {
        active_connections[i] = -1;     /* -1 означает свободный слот */
    }

    /* Обнуление структуры адреса сервера */
    memset(&address, 0, sizeof(address));

    /* Создание TCP сокета */
    if ((sock = socket(AF_INET, SOCK_STREAM, 0)) < 0) {
        printf("Failed to create socket: %s\n", strerror(errno));
        vTaskDelete(NULL);
        return;
    }

    /* Установка опции переиспользования адреса для избежания ошибок "Address already in use" */
    if (setsockopt(sock, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) < 0) {
        printf("setsockopt failed: %s\n", strerror(errno));
        close(sock);
        vTaskDelete(NULL);
        return;
    }

    /* Установка неблокирующего режима для серверного сокета */
    int flags = fcntl(sock, F_GETFL, 0);
    fcntl(sock, F_SETFL, flags | O_NONBLOCK);

    /* Настройка структуры адреса сервера */
    address.sin_family = AF_INET;           /* Семейство адресов - IPv4 */
    address.sin_port = htons(ECHO_PORT);    /* Порт в сетевом порядке байт */
    address.sin_addr.s_addr = INADDR_ANY;   /* Принимать соединения на все интерфейсы */

    /* Привязка сокета к адресу и порту */
    if (bind(sock, (struct sockaddr *)&address, sizeof(address)) < 0) {
        printf("Bind failed on port %d: %s\n", ECHO_PORT, strerror(errno));
        close(sock);
        vTaskDelete(NULL);
        return;
    }

    /* Перевод сокета в режим прослушивания */
    if (listen(sock, MAX_CONNECTIONS) < 0) {
        printf("Listen failed: %s\n", strerror(errno));
        close(sock);
        vTaskDelete(NULL);
        return;
    }

    printf("Echo server listening on port %d\n", ECHO_PORT);

    size = sizeof(remote);

    /* Основной цикл сервера - принятие новых соединений */
    while (1) {
        /* Принятие нового соединения */
        int client_sock = accept(sock, (struct sockaddr *)&remote, &size);
        
        if (client_sock > 0) {
            /* Успешное принятие соединения */
            printf("New connection accepted from %s:%d, socket: %d\n", 
                   inet_ntoa(remote.sin_addr), ntohs(remote.sin_port), client_sock);
            
            /* Поиск свободного слота для нового соединения */
            int slot_found = 0;
            for (int i = 0; i < MAX_CONNECTIONS; i++) {
                if (active_connections[i] == -1) {
                    active_connections[i] = client_sock;
                    slot_found = 1;
                    
                    /* Создание отдельной задачи для обработки соединения */
                    xTaskCreate(process_echo_request,
                        "echo_task",                    /* Имя задачи */
                        THREAD_STACKSIZE,               /* Размер стека */
                        (void*)(intptr_t)client_sock,   /* Параметр - дескриптор сокета */
                        tskIDLE_PRIORITY + 1,           /* Приоритет */
                        NULL);                          /* Дескриптор задачи */
                    break;
                }
            }
            
            /* Если свободных слотов нет - закрываем соединение */
            if (!slot_found) {
                printf("Maximum connections reached, rejecting socket %d\n", client_sock);
                close(client_sock);
            }
        } else {
            /* Если соединений нет - небольшая задержка для снижения нагрузки на CPU */
            vTaskDelay(pdMS_TO_TICKS(10));
        }
    }
    
    /* Закрытие серверного сокета (теоретически недостижимый код) */
    close(sock);
    
    /* Удаление задачи сервера */
    vTaskDelete(NULL);
}

/*-----------------------------------------------------------------------------*/