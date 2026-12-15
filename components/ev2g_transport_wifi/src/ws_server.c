#include "ev2g_wifi_transport.h"

#include <stdlib.h>
#include <string.h>

#include "esp_http_server.h"
#include "esp_log.h"
#include "ev2g_http.h"
#include "ev2g_protocol.h"

static const char *TAG = "ev2g_ws";

extern const uint8_t index_html_start[] asm("_binary_index_html_start");
extern const uint8_t index_html_end[] asm("_binary_index_html_end");

typedef struct {
    ev2g_controller_t *controller;
    SemaphoreHandle_t lock;
} ws_server_ctx_t;

typedef struct {
    httpd_handle_t server;
    size_t len;
    char payload[];
} ws_broadcast_work_t;

static ws_server_ctx_t s_ctx = {0};
static httpd_handle_t s_server = NULL;

static const char *method_name(int method)
{
    if (method == HTTP_GET) {
        return "GET";
    }
    if (method == HTTP_POST) {
        return "POST";
    }
    return "OTHER";
}

static esp_err_t ws_handler(httpd_req_t *req)
{
    ws_server_ctx_t *ctx = (ws_server_ctx_t *)req->user_ctx;

    if (req->method == HTTP_GET) {
        ESP_LOGI(TAG, "WebSocket client connected (fd=%d)", httpd_req_to_sockfd(req));
        if (ctx != NULL && ctx->controller != NULL && ctx->controller->transport != NULL) {
            if (xSemaphoreTake(ctx->lock, pdMS_TO_TICKS(1000)) == pdTRUE) {
                ev2g_status_t tr_st = ev2g_transport_claim(ctx->controller->transport, EV2G_TRANSPORT_WIFI);
                xSemaphoreGive(ctx->lock);
                if (tr_st == EV2G_ERR_TRANSPORT_LOCKED) {
                    return ESP_FAIL;
                }
            }
        }
        return ESP_OK;
    }

    httpd_ws_frame_t rx_pkt;
    memset(&rx_pkt, 0, sizeof(rx_pkt));
    rx_pkt.type = HTTPD_WS_TYPE_TEXT;

    esp_err_t err = httpd_ws_recv_frame(req, &rx_pkt, 0);
    if (err != ESP_OK) {
        return err;
    }
    if (rx_pkt.len == 0U || rx_pkt.len >= 128U) {
        return ESP_OK;
    }

    uint8_t cmd_buf[128];
    rx_pkt.payload = cmd_buf;
    err = httpd_ws_recv_frame(req, &rx_pkt, rx_pkt.len);
    if (err != ESP_OK) {
        return err;
    }
    cmd_buf[rx_pkt.len] = '\0';

    if (xSemaphoreTake(ctx->lock, pdMS_TO_TICKS(1000)) != pdTRUE) {
        return ESP_FAIL;
    }

    char resp_buf[1024];
    size_t resp_len = 0U;
    (void)ev2g_protocol_handle_message(
        ctx->controller,
        EV2G_TRANSPORT_WIFI,
        (const char *)cmd_buf,
        rx_pkt.len,
        resp_buf,
        sizeof(resp_buf),
        &resp_len
    );
    xSemaphoreGive(ctx->lock);

    httpd_ws_frame_t tx_pkt;
    memset(&tx_pkt, 0, sizeof(tx_pkt));
    tx_pkt.type = HTTPD_WS_TYPE_TEXT;
    tx_pkt.payload = (uint8_t *)resp_buf;
    tx_pkt.len = resp_len;
    return httpd_ws_send_frame(req, &tx_pkt);
}

static esp_err_t http_dispatch_handler(httpd_req_t *req)
{
    ws_server_ctx_t *ctx = (ws_server_ctx_t *)req->user_ctx;
    char body[1024];
    ev2g_http_response_t resp = {0};

    if (xSemaphoreTake(ctx->lock, pdMS_TO_TICKS(1000)) != pdTRUE) {
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "Controller busy");
        return ESP_FAIL;
    }

    ev2g_status_t st = ev2g_http_handle_route(
        ctx->controller,
        method_name(req->method),
        req->uri,
        body,
        sizeof(body),
        &resp
    );
    xSemaphoreGive(ctx->lock);

    if (st != EV2G_OK) {
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "Internal error");
        return ESP_FAIL;
    }

    if (resp.content_kind == EV2G_CONTENT_HTML_INDEX) {
        size_t html_len = (size_t)(index_html_end - index_html_start);
        httpd_resp_set_type(req, "text/html; charset=utf-8");
        return httpd_resp_send(req, (const char *)index_html_start, (ssize_t)html_len);
    }

    if (resp.status_code == 403U) {
        httpd_resp_set_status(req, "403 Forbidden");
    } else if (resp.status_code == 404U) {
        httpd_resp_set_status(req, "404 Not Found");
    } else if (resp.status_code == 409U) {
        httpd_resp_set_status(req, "409 Conflict");
    } else if (resp.status_code >= 500U) {
        httpd_resp_set_status(req, "500 Internal Server Error");
    } else {
        httpd_resp_set_status(req, "200 OK");
    }

    httpd_resp_set_type(
        req,
        (resp.content_kind == EV2G_CONTENT_JSON) ? "application/json" : "text/plain"
    );
    return httpd_resp_send(req, body, (ssize_t)resp.body_len);
}

static void ws_broadcast_worker(void *arg)
{
    ws_broadcast_work_t *work = (ws_broadcast_work_t *)arg;
    if (work == NULL || work->server == NULL) {
        free(work);
        return;
    }

    size_t fds_count = CONFIG_LWIP_MAX_SOCKETS;
    int client_fds[CONFIG_LWIP_MAX_SOCKETS];
    if (httpd_get_client_list(work->server, &fds_count, client_fds) == ESP_OK) {
        httpd_ws_frame_t pkt;
        memset(&pkt, 0, sizeof(pkt));
        pkt.type = HTTPD_WS_TYPE_TEXT;
        pkt.payload = (uint8_t *)work->payload;
        pkt.len = work->len;

        for (size_t i = 0; i < fds_count; ++i) {
            if (httpd_ws_get_fd_info(work->server, client_fds[i]) == HTTPD_WS_CLIENT_WEBSOCKET) {
                (void)httpd_ws_send_frame_async(work->server, client_fds[i], &pkt);
            }
        }
    }

    free(work);
}

esp_err_t ev2g_wifi_transport_broadcast(const char *frame, size_t len)
{
    if (s_server == NULL || frame == NULL || len == 0U) {
        return ESP_OK;
    }

    ws_broadcast_work_t *work = (ws_broadcast_work_t *)malloc(sizeof(ws_broadcast_work_t) + len);
    if (work == NULL) {
        return ESP_ERR_NO_MEM;
    }
    work->server = s_server;
    work->len = len;
    memcpy(work->payload, frame, len);

    esp_err_t err = httpd_queue_work(s_server, ws_broadcast_worker, work);
    if (err != ESP_OK) {
        free(work);
    }
    return err;
}

esp_err_t ev2g_ws_server_start(ev2g_controller_t *controller, SemaphoreHandle_t lock)
{
    if (controller == NULL || lock == NULL) {
        return ESP_ERR_INVALID_ARG;
    }
    if (s_server != NULL) {
        return ESP_OK;
    }

    s_ctx.controller = controller;
    s_ctx.lock = lock;

    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.max_uri_handlers = 16;

    esp_err_t err = httpd_start(&s_server, &config);
    if (err != ESP_OK) {
        s_server = NULL;
        return err;
    }

    const httpd_uri_t ws_uri = {
        .uri = "/ws",
        .method = HTTP_GET,
        .handler = ws_handler,
        .user_ctx = &s_ctx,
        .is_websocket = true,
    };
    err = httpd_register_uri_handler(s_server, &ws_uri);
    if (err != ESP_OK) {
        return err;
    }

    const httpd_uri_t routes[] = {
        { .uri = "/",                  .method = HTTP_GET,  .handler = http_dispatch_handler, .user_ctx = &s_ctx },
        { .uri = "/api/state",         .method = HTTP_GET,  .handler = http_dispatch_handler, .user_ctx = &s_ctx },
        { .uri = "/api/events",        .method = HTTP_GET,  .handler = http_dispatch_handler, .user_ctx = &s_ctx },
        { .uri = "/api/relay/grid",    .method = HTTP_POST, .handler = http_dispatch_handler, .user_ctx = &s_ctx },
        { .uri = "/api/relay/house1",  .method = HTTP_POST, .handler = http_dispatch_handler, .user_ctx = &s_ctx },
        { .uri = "/api/relay/house2",  .method = HTTP_POST, .handler = http_dispatch_handler, .user_ctx = &s_ctx },
        { .uri = "/api/emergency-off", .method = HTTP_POST, .handler = http_dispatch_handler, .user_ctx = &s_ctx },
        { .uri = "/api/clear-fault",   .method = HTTP_POST, .handler = http_dispatch_handler, .user_ctx = &s_ctx },
        { .uri = "/0",                 .method = HTTP_GET,  .handler = http_dispatch_handler, .user_ctx = &s_ctx },
        { .uri = "/1",                 .method = HTTP_GET,  .handler = http_dispatch_handler, .user_ctx = &s_ctx },
        { .uri = "/2",                 .method = HTTP_GET,  .handler = http_dispatch_handler, .user_ctx = &s_ctx },
        { .uri = "/3",                 .method = HTTP_GET,  .handler = http_dispatch_handler, .user_ctx = &s_ctx },
    };

    for (size_t i = 0; i < (sizeof(routes) / sizeof(routes[0])); ++i) {
        err = httpd_register_uri_handler(s_server, &routes[i]);
        if (err != ESP_OK) {
            return err;
        }
    }

    ESP_LOGI(TAG, "HTTP + WebSocket server listening on port %d (/ws)", config.server_port);
    return ESP_OK;
}

esp_err_t ev2g_ws_server_stop(void)
{
    if (s_server == NULL) {
        return ESP_OK;
    }
    esp_err_t err = httpd_stop(s_server);
    s_server = NULL;
    return err;
}
