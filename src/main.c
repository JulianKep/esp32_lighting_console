#include <stddef.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"
#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_log.h"
#include "nvs_flash.h"
#include "esp_http_client.h"
#include "driver/gpio.h"




#define WIFI_SSID   "Vodafone-3D67"
#define WIFI_PASS   "HduJkYaK4QYiPt8n"

#define ALL_OFF_URL  "http://192.168.0.158:8123/api/webhook/--forjfWm_xXjo3WAquTbbCsj"   // page on your LAN
#define ALL_ON_URL "http://192.168.0.158:8123/api/webhook/-1v8lPskQLhZaA4k1X-lE7Mo4"

#define ALL_OFF_PIN 16
#define ALL_ON_PIN 17

static const char *TAG = "app";

static EventGroupHandle_t wifi_event_group;
#define WIFI_CONNECTED_BIT BIT0

static void wifi_event_handler(void *arg, esp_event_base_t base,
                               int32_t id, void *data)
{
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START) {
        esp_wifi_connect();
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        ESP_LOGW(TAG, "disconnected, retrying...");
        esp_wifi_connect();
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t *event = (ip_event_got_ip_t *)data;
        ESP_LOGI(TAG, "got IP: " IPSTR, IP2STR(&event->ip_info.ip));
        xEventGroupSetBits(wifi_event_group, WIFI_CONNECTED_BIT);
    }
}

static void wifi_init_sta(void)
{
    wifi_event_group = xEventGroupCreate();

    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_sta();

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));

    ESP_ERROR_CHECK(esp_event_handler_instance_register(
        WIFI_EVENT, ESP_EVENT_ANY_ID, &wifi_event_handler, NULL, NULL));
    ESP_ERROR_CHECK(esp_event_handler_instance_register(
        IP_EVENT, IP_EVENT_STA_GOT_IP, &wifi_event_handler, NULL, NULL));

    wifi_config_t wifi_config = {
        .sta = {
            .ssid = WIFI_SSID,
            .password = WIFI_PASS,
        },
    };
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wifi_config));
    ESP_ERROR_CHECK(esp_wifi_start());

    ESP_LOGI(TAG, "connecting to %s...", WIFI_SSID);
    xEventGroupWaitBits(wifi_event_group, WIFI_CONNECTED_BIT,
                        pdFALSE, pdTRUE, portMAX_DELAY);
}

// Called for each chunk of the response body
static esp_err_t http_event_handler(esp_http_client_event_t *evt)
{
    if (evt->event_id == HTTP_EVENT_ON_DATA) {
        printf("%.*s", evt->data_len, (char *)evt->data);
    }
    return ESP_OK;
}

static void fetch_page(const char *url)
{
    esp_http_client_config_t config = {
        .url = url,
        .event_handler = http_event_handler,
        .timeout_ms = 5000,
    };
    esp_http_client_handle_t client = esp_http_client_init(&config);

    esp_err_t err = esp_http_client_perform(client);
    if (err == ESP_OK) {
        ESP_LOGI(TAG, "status = %d, content_length = %lld",
                 esp_http_client_get_status_code(client),
                 esp_http_client_get_content_length(client));
    } else {
        ESP_LOGE(TAG, "request failed: %s", esp_err_to_name(err));
    }
    esp_http_client_cleanup(client);
}


typedef struct{
    gpio_num_t pin;
    const char *url;
    const char *name;
    int prev_state;

} button_t;




static button_t buttons[] = {
    {16, "http://192.168.0.158:8123/api/webhook/--forjfWm_xXjo3WAquTbbCsj", "all_off_button", 0},
    {17, "http://192.168.0.158:8123/api/webhook/-1v8lPskQLhZaA4k1X-lE7Mo4", "all_on_button", 0},
    {21, "http://192.168.0.158:8123/api/webhook/-ovC5_XHMGotfTYV7ASwrLC7e", "moody_button", 0},
    {22, "http://192.168.0.158:8123/api/webhook/-pdtxU8HfXmIp6bPZZgHB6FzD", "very_moody_button", 0},
};

void app_main(void){

    //initalize networking
    ESP_ERROR_CHECK(nvs_flash_init());
    wifi_init_sta();

    //initialize button pins
    for(size_t i = 0; i < sizeof(buttons) / sizeof(buttons[0]); i++){
        gpio_set_direction(buttons[i].pin, GPIO_MODE_INPUT);
        gpio_pullup_en(buttons[i].pin);
    }


    while(1){

        for (size_t i = 0; i < sizeof(buttons) / sizeof(buttons[0]); i++){

            if(gpio_get_level(buttons[i].pin) == 0 && buttons[i].prev_state == 0){
                ESP_LOGI(TAG, "%s pressed", buttons[i].name);
                fetch_page(buttons[i].url);
                buttons[i].prev_state = 1;
            } else if(gpio_get_level(buttons[i].pin) == 1 && buttons[i].prev_state == 1){
                buttons[i].prev_state = 0;
            }

        }

        vTaskDelay(1);


    }

}