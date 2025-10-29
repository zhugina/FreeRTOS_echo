#ifndef ECHO_H
#define ECHO_H

#include "FreeRTOS.h"
#include "task.h"
#include <stdint.h>

void print_echo_app_header();
void echo_application_thread(void *arg);

#endif