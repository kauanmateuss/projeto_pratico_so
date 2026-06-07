#include <stdio.h>
#include <string.h>
#include "pico/stdlib.h"
#include "hardware/adc.h"
#include "hardware/gpio.h"

#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include "semphr.h"

// incluindo a lib do edge impulse
#include "edge-impulse-sdk/classifier/ei_run_classifier.h"

// Definição dos pinos dos LEDS e botao
#define LED_RED_PIN 13
#define LED_GREEN_PIN 11
#define BTN_PIN 5

// Definição dos Pinos do Joystick
#define JOY_X_PIN 26
#define JOY_Y_PIN 27

// Estruturas e Handlers
typedef struct {
    int16_t temperatura_x;
    int16_t vibracao_y;
} DadosSensores_t;

typedef struct {
    char texto[80];
} MensagemSerial_t;

// Filas e Semaforos
QueueHandle_t xFilaSensores;
QueueHandle_t xFilaMensagem;
SemaphoreHandle_t xSemaforoBotao;

// Handles das tarefas para suspender/retomar
TaskHandle_t xHandleSensores = NULL; // Null indica que a tarefa ainda não foi criada
TaskHandle_t xHandleIA = NULL;

// Protótipos das funções das tasks
void vTaskSensores(void *pvParameters);
void vTaskIA(void *pvParameters);
void vTaskMensagem(void *pvParameters);
void vTaskBotao(void *pvParameters);
void botao_isr_callback(uint gpio, uint32_t events);

// Prototipo da funcao de map de valores
int16_t map(int16_t x, int16_t in_min, int16_t in_max, int16_t out_min, int16_t out_max);

// rotina de interrupcao do botao
void botao_isr_callback(uint gpio, uint32_t events) {
    BaseType_t xHigherPriorityTaskWoken = pdFALSE;  // Indica se a tarefa acordada tem prioridade maior que a tarefa atual
    
    // Se a interrupção veio do botão do joystick
    if (gpio == BTN_PIN) {
        // "Dá" o semáforo para acordar a vTaskBotao
        xSemaphoreGiveFromISR(xSemaforoBotao, &xHigherPriorityTaskWoken);
        
        // Força troca de contexto imediata se a vTaskBotao tiver prioridade alta
        portYIELD_FROM_ISR(xHigherPriorityTaskWoken);
    }
}

int main()
{
    stdio_init_all();
    
    // Configuracao do leds
    gpio_init(LED_RED_PIN);
    gpio_set_dir(LED_RED_PIN, GPIO_OUT);
    gpio_put(LED_RED_PIN, 0); // Desliga o LED vermelho para indicar que o sistema está inicializando

    gpio_init(LED_GREEN_PIN);
    gpio_set_dir(LED_GREEN_PIN, GPIO_OUT);
    gpio_put(LED_GREEN_PIN, 1); // Liga o LED verde para indicar que o sistema está ativo

    gpio_init(BTN_PIN);
    gpio_set_dir(BTN_PIN, GPIO_IN);
    gpio_pull_up(BTN_PIN); // Ativa o pull-up interno para o botão
    gpio_set_irq_enabled_with_callback(BTN_PIN, GPIO_IRQ_EDGE_FALL, true, &botao_isr_callback); // Configura a interrupção para borda de descida (quando o botão é pressionado)


    adc_init();
    adc_gpio_init(JOY_X_PIN);
    adc_gpio_init(JOY_Y_PIN);


    // Cria as filas e semaforos
    xFilaSensores = xQueueCreate(5, sizeof(DadosSensores_t));
    xFilaMensagem = xQueueCreate(10, sizeof(MensagemSerial_t));

    // Cria o Semáforo Binário
    xSemaforoBotao = xSemaphoreCreateBinary();

    // Verifica se as filas e semáforo foram criados com sucesso antes de criar as tarefas
    if (xFilaSensores != NULL && xFilaMensagem != NULL && xSemaforoBotao != NULL) {
        
        // Cria as Tasks (guardando os handles daquelas que vamos suspender)
        xTaskCreate(vTaskSensores, "Sensores", 256, NULL, 3, &xHandleSensores);
        xTaskCreate(vTaskIA,       "TinyML",   2048, NULL, 2, &xHandleIA);
        xTaskCreate(vTaskMensagem, "Serial",   256, NULL, 1, NULL);
        xTaskCreate(vTaskBotao,    "Botao",    256, NULL, 4, NULL); // Prioridade Máxima para destravar o sistema

        vTaskStartScheduler();
    }

    while (true) {
        // printf("Hello, world!\n");

        // adc_select_input(0); // Seleciona o canal do Joystick X
        // uint16_t joy_x_value = adc_read(); // Lê o valor do joystick X

        // adc_select_input(1); 
        // uint16_t joy_y_value = adc_read(); // Le o valor do joystick Y

        // printf("Joy X: %d | Joy Y: %d\n", joy_x_value, joy_y_value);

        // sleep_ms(100); 
    }
}



// Implementacao das funcoes das tasks
void vTaskSensores(void *pvParameters) {
    DadosSensores_t dados; // Variario do tipo Dados sensores que definimos no topo
   
    // Laço da tarefa
    while (true) {
        // Le os valores dos sensores
        adc_select_input(0);
        dados.temperatura_x = map(adc_read(), 2038, 4095, 0, 100);
        adc_select_input(1);
        dados.vibracao_y = map(adc_read(), 2035, 4095, 0, 100);

        xQueueSend(xFilaSensores, &dados, 0); // Envia os dados para a fila (sem bloqueio)
        vTaskDelay(pdMS_TO_TICKS(100)); // Lê a cada 100ms
    }
}

void vTaskIA(void *pvParameters) {
    DadosSensores_t dados_recebidos;
    MensagemSerial_t msg;

    // Buffer de features para o modelo, começa vazio e sera preenchido com os dados
    float features_buffer[EI_CLASSIFIER_DSP_INPUT_FRAME_SIZE] = {0};

    while (true) {
        if (xQueueReceive(xFilaSensores, &dados_recebidos, portMAX_DELAY) == pdPASS) {
            
            // 1. Desloca os dados antigos para trás no array
            for (int i = 0; i < EI_CLASSIFIER_DSP_INPUT_FRAME_SIZE - 2; i++) {
                features_buffer[i] = features_buffer[i + 2];
            }
            
            // 2. Insere as leituras reais do ADC no final do array
            features_buffer[EI_CLASSIFIER_DSP_INPUT_FRAME_SIZE - 2] = (float)dados_recebidos.temperatura_x;
            features_buffer[EI_CLASSIFIER_DSP_INPUT_FRAME_SIZE - 1] = (float)dados_recebidos.vibracao_y;

            // 3. Converte o buffer de C para o formato que a IA entende
            signal_t signal;
            numpy::signal_from_buffer(features_buffer, EI_CLASSIFIER_DSP_INPUT_FRAME_SIZE, &signal);
            
            ei_impulse_result_t result = { 0 };

            // 4. RODA O MODELO TREINADO!
            EI_IMPULSE_ERROR res = run_classifier(&signal, &result, false);

            if (res == EI_IMPULSE_OK) {
                // Imprime a certeza da IA apenas para debug visual
                sprintf(msg.texto, "[IA] Normal: %.2f | Anomalia: %.2f", result.classification[2].value, result.classification[0].value);
                xQueueSend(xFilaMensagem, &msg, 0);

                // Procura a classe "anomalia"
                for (size_t ix = 0; ix < EI_CLASSIFIER_LABEL_COUNT; ix++) {
                    if (strcmp(result.classification[ix].label, "anomalia") == 0) {
                        
                        // Se a rede neural tiver mais de 80% de certeza
                        if (result.classification[ix].value > 0.60f) {
                            
                            gpio_put(LED_GREEN_PIN, 0);
                            gpio_put(LED_RED_PIN, 1);

                            strcpy(msg.texto, "[ALERTA] FALHA CRITICA DETECTADA PELA IA! Sistema bloqueado.");
                            xQueueSend(xFilaMensagem, &msg, 0);

                            // S.O. entra em ação suspendendo os processos
                            vTaskSuspend(xHandleSensores);
                            vTaskSuspend(NULL); 
                        }
                    }
                }
            }
        }
    }
}


void vTaskMensagem(void *pvParameters) {
    MensagemSerial_t msg_recebida;
    while (true) {
        // Bloqueia até chegar uma mensagem na fila
        if (xQueueReceive(xFilaMensagem, &msg_recebida, portMAX_DELAY) == pdPASS) {
            printf("%s\n", msg_recebida.texto);
        }
    }
}

void vTaskBotao(void *pvParameters) {
    MensagemSerial_t msg;
    while (true) {
        // Bloqueia a tarefa infinitamente até o semáforo ser "dado" pela ISR
        if (xSemaphoreTake(xSemaforoBotao, portMAX_DELAY) == pdTRUE) {
            
            // Só executa daqui para baixo se o botão foi pressionado!
            
            // Restaura LEDs
            gpio_put(LED_RED_PIN, 0);
            gpio_put(LED_GREEN_PIN, 1);

            // Avisa o serial
            strcpy(msg.texto, "[SISTEMA] Reiniciado pelo operador.");
            xQueueSend(xFilaMensagem, &msg, 0);

            // Descongela as tarefas
            vTaskResume(xHandleSensores);
            vTaskResume(xHandleIA);

            // Delay anti-bouncing do botão (evita múltiplos cliques indesejados)
            vTaskDelay(pdMS_TO_TICKS(300));
        }
    }
}


// Corpo da função para map dos valores
int16_t map(int16_t x, int16_t in_min, int16_t in_max, int16_t out_min, int16_t out_max){
    return (x - in_min) * (out_max - out_min) / (in_max - in_min) + out_min;
}