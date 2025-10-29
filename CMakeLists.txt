cmake_minimum_required(VERSION 3.10)
project(FreeRTOS_Echo_Server C)

# Настройка стандарта C
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

# Настройка компилятора. Зависит от выбранной платформы
set(CMAKE_C_COMPILER gcc)

# Указываем, что выходной файл должен быть с расширением .elf
set(CMAKE_EXECUTABLE_SUFFIX ".elf")

# Указываем расположение проекта FreeRTOS
set(FREERTOS_SOURCE "${CMAKE_SOURCE_DIR}/../FreeRTOS/FreeRTOS/Source")

# Пути для поиска заголовков
include_directories(
    ${CMAKE_SOURCE_DIR}
    ${FREERTOS_SOURCE}/include #заголовки FreeRTOS
    ${CMAKE_SOURCE_DIR}/Posix_GCC #для эмуляции на QEMU можно выбрать CORTEX_MPS2_QEMU_IAR_GCC
    ${FREERTOS_SOURCE}/portable/ThirdParty/GCC/Posix #портирование выбранной платформы
)

# Флаги компиляции
set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -pthread -DDEBUG=1")

# Поиск пакетов
find_package(PkgConfig REQUIRED)
pkg_check_modules(LWIP REQUIRED lwip)

# Добавление include директорий из lwip
include_directories(${LWIP_INCLUDE_DIRS})

# Исходные файлы
set(SOURCES
    main.c
    echo.c
    echo.h
    ${FREERTOS_SOURCE}/croutine.c
    ${FREERTOS_SOURCE}/event_groups.c
    ${FREERTOS_SOURCE}/list.c
    ${FREERTOS_SOURCE}/queue.c
    ${FREERTOS_SOURCE}/stream_buffer.c
    ${FREERTOS_SOURCE}/tasks.c
    ${FREERTOS_SOURCE}/timers.c
    ${FREERTOS_SOURCE}/portable/ThirdParty/GCC/Posix/port.c
    ${FREERTOS_SOURCE}/portable/ThirdParty/GCC/Posix/portmacro.h
    ${FREERTOS_SOURCE}/portable/ThirdParty/GCC/Posix/utils/wait_for_event.h
    ${FREERTOS_SOURCE}/portable/ThirdParty/GCC/Posix/utils/wait_for_event.c
    ${FREERTOS_SOURCE}/portable/MemMang/heap_3.c
)

# Создание исполняемого файла
add_executable(freertos_echo ${SOURCES})

# Линковка с библиотеками
target_link_libraries(freertos_echo 
    ${LWIP_LIBRARIES}
    pthread
    rt
)

# Дополнительные флаги
target_compile_definitions(freertos_echo PRIVATE
    LWIP_TIMEVAL_PRIVATE=0
    LWIP_SOCKET=1
    LWIP_NETIF_API=1
)

target_compile_options(freertos_echo PRIVATE
    -Wall
    -Wextra
    -Wno-unused-parameter
)