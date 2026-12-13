cmake_minimum_required(VERSION 3.20.0)
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})

project(SMF)

target_sources(app PRIVATE 
    src/main.c 
    src/drivers/comm_thread.c
    src/drivers/hfclk.c
    src/drivers/pms5003.c
    src/sampling.c
    src/validation.c
)
