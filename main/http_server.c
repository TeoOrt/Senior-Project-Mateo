#include "http_server.h"

#include <string.h>

#include "esp_http_server.h"
#include "esp_log.h"
#include "ev2g_http.h"

static const char *TAG = "ev2g_http_srv";

extern const uint8_t index_html_start[] asm("_binary_index_html_start");
extern const uint8_t index_html_end[] asm("_binary_index_html_end");

typedef struct {
    ev2g_controller_t *controller;
    SemaphoreHandle_t lock;
} server_ctx_t;

static server_ctx_t s_ctx = {0};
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

static esp_err_t dispatch_handler(httpd_req_t *req)
{
    server_ctx_t *ctx = (server_ctx_t *)req->user_ctx;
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

esp_err_t ev2g_http_server_start(ev2g_controller_t *controller, SemaphoreHandle_t lock)
{
    if (controller == NULL || lock == NULL) {
        return ESP_ERR_INVALID_ARG;
    }

    s_ctx.controller = controller;
    s_ctx.lock = lock;

    if (s_server != NULL) {
        return ESP_OK;
    }

    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.max_uri_handlers = 16;

    esp_err_t err = httpd_start(&s_server, &config);
    if (err != ESP_OK) {
        s_server = NULL;
        return err;
    }

    const httpd_uri_t routes[] = {
        { .uri = "/",                  .method = HTTP_GET,  .handler = dispatch_handler, .user_ctx = &s_ctx },
        { .uri = "/api/state",         .method = HTTP_GET,  .handler = dispatch_handler, .user_ctx = &s_ctx },
        { .uri = "/api/events",        .method = HTTP_GET,  .handler = dispatch_handler, .user_ctx = &s_ctx },
        { .uri = "/api/relay/grid",    .method = HTTP_POST, .handler = dispatch_handler, .user_ctx = &s_ctx },
        { .uri = "/api/relay/house1",  .method = HTTP_POST, .handler = dispatch_handler, .user_ctx = &s_ctx },
        { .uri = "/api/relay/house2",  .method = HTTP_POST, .handler = dispatch_handler, .user_ctx = &s_ctx },
        { .uri = "/api/emergency-off", .method = HTTP_POST, .handler = dispatch_handler, .user_ctx = &s_ctx },
        { .uri = "/api/clear-fault",   .method = HTTP_POST, .handler = dispatch_handler, .user_ctx = &s_ctx },
        { .uri = "/0",                 .method = HTTP_GET,  .handler = dispatch_handler, .user_ctx = &s_ctx },
        { .uri = "/1",                 .method = HTTP_GET,  .handler = dispatch_handler, .user_ctx = &s_ctx },
        { .uri = "/2",                 .method = HTTP_GET,  .handler = dispatch_handler, .user_ctx = &s_ctx },
        { .uri = "/3",                 .method = HTTP_GET,  .handler = dispatch_handler, .user_ctx = &s_ctx },
    };

    for (size_t i = 0; i < (sizeof(routes) / sizeof(routes[0])); ++i) {
        err = httpd_register_uri_handler(s_server, &routes[i]);
        if (err != ESP_OK) {
            return err;
        }
    }

    ESP_LOGI(TAG, "HTTP server listening on port %d", config.server_port);
    return ESP_OK;
}

esp_err_t ev2g_http_server_stop(void)
{
    if (s_server == NULL) {
        return ESP_OK;
    }
    esp_err_t err = httpd_stop(s_server);
    s_server = NULL;
    return err;
}
