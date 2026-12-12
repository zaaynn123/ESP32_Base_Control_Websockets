#include "web_server.h"

#include <stdio.h>
#include <string.h>

#include "control.h"
#include "esp_check.h"
#include "esp_http_server.h"
#include "esp_log.h"
#include "esp_spiffs.h"

#define SPIFFS_BASE     "/spiffs"
#define INDEX_HTML_PATH SPIFFS_BASE "/index.html"
#define FILE_CHUNK_SIZE 512
#define MAX_MESSAGE_LEN 15 /* longest command is 7 characters */
#define MAX_WS_CLIENTS  8

static const char *TAG = "web_server";
static httpd_handle_t Server;

static esp_err_t index_handler(httpd_req_t *req)
{
    FILE *file = fopen(INDEX_HTML_PATH, "r");
    if (file == NULL)
    {
        ESP_LOGE(TAG, "%s not found, was the storage partition flashed?", INDEX_HTML_PATH);
        return httpd_resp_send_err(req, HTTPD_404_NOT_FOUND, "index.html not found");
    }

    /* Stream the page so its size is not limited by a RAM buffer. */
    httpd_resp_set_type(req, "text/html");
    char chunk[FILE_CHUNK_SIZE];
    size_t length;
    esp_err_t err = ESP_OK;
    while ((length = fread(chunk, 1, sizeof chunk, file)) > 0)
    {
        err = httpd_resp_send_chunk(req, chunk, (ssize_t)length);
        if (err != ESP_OK)
        {
            break;
        }
    }
    fclose(file);

    if (err == ESP_OK)
    {
        err = httpd_resp_send_chunk(req, NULL, 0);
    }
    return err;
}

static void broadcast_work(void *arg)
{
    (void)arg;

    char state[32];
    control_format_state(state, sizeof state);
    httpd_ws_frame_t frame = {
        .type    = HTTPD_WS_TYPE_TEXT,
        .payload = (uint8_t *)state,
        .len     = strlen(state),
    };

    int clients[MAX_WS_CLIENTS];
    size_t count = MAX_WS_CLIENTS;
    if (httpd_get_client_list(Server, &count, clients) != ESP_OK)
    {
        return;
    }
    for (size_t i = 0; i < count; i++)
    {
        if (httpd_ws_get_fd_info(Server, clients[i]) == HTTPD_WS_CLIENT_WEBSOCKET)
        {
            (void)httpd_ws_send_frame_async(Server, clients[i], &frame);
        }
    }
}

void web_server_broadcast_state(void)
{
    if (Server != NULL)
    {
        (void)httpd_queue_work(Server, broadcast_work, NULL);
    }
}

static esp_err_t ws_handler(httpd_req_t *req)
{
    if (req->method == HTTP_GET)
    {
        ESP_LOGI(TAG, "WebSocket client connected");
        web_server_broadcast_state(); /* let the new page show the current state */
        return ESP_OK;
    }

    httpd_ws_frame_t frame = {0};
    ESP_RETURN_ON_ERROR(httpd_ws_recv_frame(req, &frame, 0), TAG, "frame length");
    if (frame.type != HTTPD_WS_TYPE_TEXT || frame.len == 0)
    {
        return ESP_OK;
    }
    if (frame.len > MAX_MESSAGE_LEN)
    {
        ESP_LOGW(TAG, "message of %u bytes rejected", (unsigned)frame.len);
        return ESP_ERR_INVALID_SIZE; /* closes this connection */
    }

    char message[MAX_MESSAGE_LEN + 1] = {0};
    frame.payload = (uint8_t *)message;
    ESP_RETURN_ON_ERROR(httpd_ws_recv_frame(req, &frame, frame.len), TAG, "frame payload");

    if (!control_post(message))
    {
        ESP_LOGW(TAG, "unknown command \"%s\"", message);
    }
    return ESP_OK;
}

static esp_err_t mount_storage(void)
{
    const esp_vfs_spiffs_conf_t conf = {
        .base_path              = SPIFFS_BASE,
        .partition_label        = NULL,
        .max_files              = 4,
        .format_if_mount_failed = false,
    };
    return esp_vfs_spiffs_register(&conf);
}

esp_err_t web_server_start(void)
{
    esp_err_t err = mount_storage();
    if (err != ESP_OK)
    {
        /* Keep going: the WebSocket still works, the page will return 404. */
        ESP_LOGE(TAG, "SPIFFS mount failed (%s), flash the storage partition", esp_err_to_name(err));
    }

    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.lru_purge_enable = true; /* reuse sockets left open by phones */
    ESP_RETURN_ON_ERROR(httpd_start(&Server, &config), TAG, "httpd_start");

    const httpd_uri_t index_uri = {
        .uri     = "/",
        .method  = HTTP_GET,
        .handler = index_handler,
    };
    const httpd_uri_t ws_uri = {
        .uri          = "/ws",
        .method       = HTTP_GET,
        .handler      = ws_handler,
        .is_websocket = true,
    };
    ESP_RETURN_ON_ERROR(httpd_register_uri_handler(Server, &index_uri), TAG, "register /");
    ESP_RETURN_ON_ERROR(httpd_register_uri_handler(Server, &ws_uri), TAG, "register /ws");

    ESP_LOGI(TAG, "web server started");
    return ESP_OK;
}
