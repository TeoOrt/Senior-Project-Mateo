/*
 * Interactive Host Simulator (POSIX) for EP Electric EV2G.
 *
 * Runs the EXACT same components/ev2g_core/ logic + test/fake_hal.c + web/index.html
 * on http://127.0.0.1:8080 so humans and agents can test the full UI and safety
 * interlocks in a browser without flashing a physical ESP32.
 *
 * Extra simulator-only routes:
 *   POST /sim/battery/high   -> Set simulated battery to 2600 mV (90%) and poll
 *   POST /sim/battery/low    -> Set simulated battery to 1050 mV (40%) and poll
 *   POST /sim/adc-fault      -> Inject an ADC read fault and poll telemetry
 */
#define _POSIX_C_SOURCE 200809L

#include <arpa/inet.h>
#include <netinet/in.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#include "ev2g_battery.h"
#include "ev2g_http.h"
#include "ev2g_protocol.h"
#include "ev2g_relays.h"
#include "ev2g_transport.h"
#include "fake_hal.h"

#define SIM_PORT 8080

static char *load_index_html(size_t *out_len)
{
    FILE *fp = fopen("web/index.html", "rb");
    if (fp == NULL) {
        return NULL;
    }
    if (fseek(fp, 0, SEEK_END) != 0) {
        fclose(fp);
        return NULL;
    }
    long sz = ftell(fp);
    if (sz <= 0 || fseek(fp, 0, SEEK_SET) != 0) {
        fclose(fp);
        return NULL;
    }
    char *buf = (char *)malloc((size_t)sz + 1U);
    if (buf == NULL) {
        fclose(fp);
        return NULL;
    }
    size_t read_n = fread(buf, 1U, (size_t)sz, fp);
    fclose(fp);
    buf[read_n] = '\0';
    *out_len = read_n;
    return buf;
}

static void send_http(int fd, uint16_t status, const char *ctype, const char *body, size_t body_len)
{
    const char *reason = (status == 200U) ? "OK"
                       : (status == 409U) ? "Conflict"
                       : (status == 404U) ? "Not Found"
                                          : "Internal Server Error";
    char hdr[256];
    int n = snprintf(
        hdr,
        sizeof(hdr),
        "HTTP/1.1 %u %s\r\nContent-Type: %s\r\nContent-Length: %zu\r\nConnection: close\r\n\r\n",
        (unsigned int)status,
        reason,
        ctype,
        body_len
    );
    if (n > 0) {
        (void)write(fd, hdr, (size_t)n);
    }
    if (body_len > 0U) {
        (void)write(fd, body, body_len);
    }
}

int main(void)
{
    size_t html_len = 0U;
    char *html = load_index_html(&html_len);
    if (html == NULL) {
        fprintf(stderr, "Failed to read web/index.html (run from repository root)\n");
        return 1;
    }

    fake_hal_state_t hw;
    ev2g_hal_t hal;
    fake_hal_init(&hw, &hal);
    hw.adc_raw[EV2G_ADC_BATTERY] = 3100U; /* ~2498 mV -> 90% */

    fake_transport_state_t tr_hw;
    ev2g_transport_hal_t tr_hal;
    fake_transport_hal_init(&tr_hw, &tr_hal);

    ev2g_controller_t ctrl;
    ev2g_transport_manager_t tr_mgr;
    if (ev2g_controller_init(&ctrl, &hal) != EV2G_OK ||
        ev2g_transport_init(&tr_mgr, &tr_hal, &ctrl.events) != EV2G_OK) {
        fprintf(stderr, "Controller or transport init failed\n");
        free(html);
        return 1;
    }
    ev2g_controller_attach_transport(&ctrl, &tr_mgr);
    (void)ev2g_controller_poll_telemetry(&ctrl);

    int srv = socket(AF_INET, SOCK_STREAM, 0);
    if (srv < 0) {
        perror("socket");
        free(html);
        return 1;
    }

    int opt = 1;
    (void)setsockopt(srv, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    addr.sin_port = htons(SIM_PORT);

    if (bind(srv, (struct sockaddr *)&addr, sizeof(addr)) < 0 || listen(srv, 8) < 0) {
        perror("bind/listen");
        close(srv);
        free(html);
        return 1;
    }

    printf("EV2G Host Simulator listening at http://127.0.0.1:%d\n", SIM_PORT);

    for (;;) {
        int client = accept(srv, NULL, NULL);
        if (client < 0) {
            continue;
        }

        char req[1024];
        ssize_t r = read(client, req, sizeof(req) - 1U);
        if (r > 0) {
            char method[16];
            char path[128];
            if (ev2g_http_parse_request_line(req, (size_t)r, method, sizeof(method), path, sizeof(path)) == EV2G_OK) {
                char body[1024];
                ev2g_http_response_t resp = {0};

                if (strcmp(method, "POST") == 0 && strcmp(path, "/sim/battery/low") == 0) {
                    hw.adc_raw[EV2G_ADC_BATTERY] = 1300U; /* ~1047 mV */
                    for (unsigned i = 0U; i < EV2G_FILTER_WINDOW; ++i) {
                        (void)ev2g_controller_poll_telemetry(&ctrl);
                    }
                    (void)ev2g_http_handle_route(&ctrl, "GET", "/api/state", body, sizeof(body), &resp);
                } else if (strcmp(method, "POST") == 0 && strcmp(path, "/sim/battery/high") == 0) {
                    hw.adc_raw[EV2G_ADC_BATTERY] = 3200U; /* ~2579 mV */
                    for (unsigned i = 0U; i < EV2G_FILTER_WINDOW; ++i) {
                        (void)ev2g_controller_poll_telemetry(&ctrl);
                    }
                    (void)ev2g_http_handle_route(&ctrl, "GET", "/api/state", body, sizeof(body), &resp);
                } else if (strcmp(method, "POST") == 0 && strcmp(path, "/sim/adc-fault") == 0) {
                    hw.fail_next_adc_read = true;
                    (void)ev2g_controller_poll_telemetry(&ctrl);
                    (void)ev2g_http_handle_route(&ctrl, "GET", "/api/state", body, sizeof(body), &resp);
                } else if (strcmp(method, "POST") == 0 && strncmp(path, "/sim/ble/", 9U) == 0) {
                    const char *ble_cmd = path + 9U;
                    size_t out_len = 0U;
                    ev2g_status_t bst = ev2g_protocol_handle_message(&ctrl, EV2G_TRANSPORT_BLE, ble_cmd, strlen(ble_cmd), body, sizeof(body), &out_len);
                    resp.content_kind = EV2G_CONTENT_JSON;
                    resp.body_len = out_len;
                    resp.status_code = (bst == EV2G_OK) ? 200U
                                     : (bst == EV2G_ERR_TRANSPORT_LOCKED) ? 403U
                                     : (bst == EV2G_ERR_SAFETY_INTERLOCK) ? 409U
                                                                          : 400U;
                } else {
                    (void)ev2g_http_handle_route(&ctrl, method, path, body, sizeof(body), &resp);
                }

                if (resp.content_kind == EV2G_CONTENT_HTML_INDEX) {
                    send_http(client, 200U, "text/html; charset=utf-8", html, html_len);
                } else {
                    const char *ct = (resp.content_kind == EV2G_CONTENT_JSON) ? "application/json" : "text/plain";
                    send_http(client, resp.status_code, ct, body, resp.body_len);
                }
            } else {
                send_http(client, 400U, "text/plain", "Bad Request", 11U);
            }
        }
        close(client);
    }

    close(srv);
    free(html);
    return 0;
}
