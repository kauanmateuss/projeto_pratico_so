# Generated Cmake Pico project file

cmake_minimum_required(VERSION 3.13)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Define caminho para a pasta do FreeRTOS-Kernel
set(FREERTOS_KERNEL_PATH "${CMAKE_CURRENT_SOURCE_DIR}/FreeRTOS-Kernel")

# Initialise pico_sdk from installed location
# (note this can come from environment, CMake cache etc)

# == DO NOT EDIT THE FOLLOWING LINES for the Raspberry Pi Pico VS Code Extension to work ==
if(WIN32)
    set(USERHOME $ENV{USERPROFILE})
else()
    set(USERHOME $ENV{HOME})
endif()
set(sdkVersion 2.2.0)
set(toolchainVersion 14_2_Rel1)
set(picotoolVersion 2.2.0-a4)
set(picoVscode ${USERHOME}/.pico-sdk/cmake/pico-vscode.cmake)
if (EXISTS ${picoVscode})
    include(${picoVscode})
endif()
# ====================================================================================
set(PICO_BOARD pico_w CACHE STRING "Board type")

# Pull in Raspberry Pi Pico SDK (must be before project)
include(pico_sdk_import.cmake)

#Inclui o script de configuração do FreeRTOS para o chip RP2040 (Pico)
include(${FREERTOS_KERNEL_PATH}/portable/ThirdParty/GCC/RP2040/FreeRTOS_Kernel_import.cmake)

project(projeto_pratico_so C CXX ASM)

# Initialise the Raspberry Pi Pico SDK
pico_sdk_init()

# --- CORREÇÃO AQUI: Mudado para main.cpp ---
add_executable(projeto_pratico_so main.cpp )

pico_set_program_name(projeto_pratico_so "projeto_pratico_so")
pico_set_program_version(projeto_pratico_so "0.1")

# Modify the below lines to enable/disable output over UART/USB
pico_enable_stdio_uart(projeto_pratico_so 1)
pico_enable_stdio_usb(projeto_pratico_so 1)


# --- INÍCIO DA INTEGRAÇÃO DA IA (EDGE IMPULSE) ---

# Encontra todos os arquivos C++ da IA automaticamente nas pastas que você extraiu
file(GLOB_RECURSE EI_SOURCES
    "edge-impulse-sdk/classifier/*.cpp"
    "edge-impulse-sdk/classifier/*.c"
    "edge-impulse-sdk/classifier/*.cc"
    "edge-impulse-sdk/dsp/*.cpp"
    "edge-impulse-sdk/dsp/*.c"
    "edge-impulse-sdk/dsp/*.cc"
    "edge-impulse-sdk/tensorflow/*.cpp"
    "edge-impulse-sdk/tensorflow/*.c"
    "edge-impulse-sdk/tensorflow/*.cc" # <--- O motor do TFLite estava escondido aqui!
    "edge-impulse-sdk/CMSIS/*.cpp"
    "edge-impulse-sdk/CMSIS/*.c"
    "edge-impulse-sdk/CMSIS/*.cc"
    "edge-impulse-sdk/porting/clib/*.cpp"
    "edge-impulse-sdk/porting/clib/*.c"
    "edge-impulse-sdk/porting/clib/*.cc"
    "edge-impulse-sdk/third_party/*.cpp"
    "edge-impulse-sdk/third_party/*.c"
    "edge-impulse-sdk/third_party/*.cc"
    "tflite-model/*.cpp"
    "tflite-model/*.c"
    "tflite-model/*.cc"
    "model-parameters/*.cpp"
    "model-parameters/*.c"
    "model-parameters/*.cc"
)

# Vincula os arquivos C++ da IA ao seu executável
target_sources(projeto_pratico_so PRIVATE ${EI_SOURCES})

# Configuração para compilar a biblioteca Edge Impulse 
target_compile_definitions(projeto_pratico_so PRIVATE 
    EI_PORTING_CLIB=1
    TF_LITE_DISABLE_X86_NEON=1
)

# Add the standard include files to the build + Pastas do Edge Impulse
target_include_directories(projeto_pratico_so PRIVATE
        ${CMAKE_CURRENT_LIST_DIR}
        ${CMAKE_CURRENT_SOURCE_DIR}/edge-impulse-sdk
        ${CMAKE_CURRENT_SOURCE_DIR}/model-parameters
        ${CMAKE_CURRENT_SOURCE_DIR}/tflite-model
)
# --- FIM DA INTEGRAÇÃO DA IA ---


# Add the standard library to the build
target_link_libraries(projeto_pratico_so
        pico_stdlib
        hardware_adc
        FreeRTOS-Kernel
        FreeRTOS-Kernel-Heap4
        )

# Add any user requested libraries
target_link_libraries(projeto_pratico_so 
        
        )

pico_add_extra_outputs(projeto_pratico_so)