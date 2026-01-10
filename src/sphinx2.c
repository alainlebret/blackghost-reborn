/*
 * ENSICAEN
 * 6 Boulevard Maréchal Juin
 * F-14050 Caen Cedex
 *
 * Unix System Programming Laboratory Work / TP de programmation système Unix
 * "Interprocess Communication" / "Communication interprocessus"
 *
 * Copyright (C) 1995-2025 Alain Lebret
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *    http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define SPHX_ENV_SESSION "SPHINX_SESSION"

#define SPHX_OK     0
#define SPHX_FAIL   1
#define SPHX_SYSERR 2

#define TOKEN_MIN_LEN 24
#define TOKEN_MAX_LEN 80

static const char *SECRET = "sphinx_stub_secret_v1";

static uint32_t fnv1a32(const unsigned char *data, size_t n) {
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < n; i++) { h ^= (uint32_t)data[i]; h *= 16777619u; }
    return h;
}

static int read_urandom(void *buf, size_t n) {
    int fd = open("/dev/urandom", O_RDONLY);
    if (fd < 0) return -1;
    size_t off = 0;
    while (off < n) {
        ssize_t r = read(fd, (unsigned char*)buf + off, n - off);
        if (r < 0) { if (errno == EINTR) continue; close(fd); return -1; }
        if (r == 0) { close(fd); return -1; }
        off += (size_t)r;
    }
    close(fd);
    return 0;
}

static char b62(unsigned char x) {
    static const char a[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789";
    return a[x % 62];
}

static int get_session8(char out[9]) {
    const char *s = getenv(SPHX_ENV_SESSION);
    if (!s) return -1;
    if (strlen(s) < 8) return -1;
    memcpy(out, s, 8);
    out[8] = '\0';
    return 0;
}

static int make_nonce(char out[13]) {
    unsigned char b[12];
    if (read_urandom(b, sizeof(b)) != 0) return -1;
    for (size_t i = 0; i < 12; i++) out[i] = b62(b[i]);
    out[12] = '\0';
    return 0;
}

static void make_checksum_hex8(char out[9], const char *session8, int level, const char *nonce) {
    char msg[256];
    int n = snprintf(msg, sizeof(msg), "%s|%s|%d|%s", SECRET, session8, level, nonce);
    if (n < 0) n = 0;
    uint32_t h = fnv1a32((const unsigned char*)msg, (size_t)n);
    snprintf(out, 9, "%08x", (unsigned)h);
}

static int parse_and_verify_token(const char *tok, int expected_level, const char *session8) {
    if (!tok) return -1;
    size_t L = strlen(tok);
    if (L < TOKEN_MIN_LEN || L > TOKEN_MAX_LEN) return -1;

    /* Format: <level>-<sess8>-<nonce12>-<chk8> */
    int level = 0;
    char sess[9] = {0};
    char nonce[13] = {0};
    char chk[9] = {0};

    /* sscanf borné */
    if (sscanf(tok, "%d-%8[^-]-%12[^-]-%8s", &level, sess, nonce, chk) != 4) return -1;
    if (level != expected_level) return -1;
    if (strcmp(sess, session8) != 0) return -1;

    char expected[9];
    make_checksum_hex8(expected, session8, expected_level, nonce);
    if (strncmp(expected, chk, 8) != 0) return -1;

    return 0;
}

static int build_token(char *out, size_t out_sz, int out_level, const char *session8) {
    char nonce[13];
    char chk[9];
    if (make_nonce(nonce) != 0) return -1;
    make_checksum_hex8(chk, session8, out_level, nonce);

    int n = snprintf(out, out_sz, "%d-%s-%s-%s", out_level, session8, nonce, chk);
    if (n < 0) return -1;
    if ((size_t)n >= out_sz) return -1;
    size_t L = (size_t)n;
    if (L < TOKEN_MIN_LEN || L > TOKEN_MAX_LEN) return -1;
    return 0;
}

static const char *get_arg_token(int argc, char **argv) {
    for (int i = 1; i + 1 < argc; i++) {
        if (strcmp(argv[i], "--token") == 0) return argv[i + 1];
    }
    return NULL;
}

int main(int argc, char **argv) {
    char session8[9];
    if (get_session8(session8) != 0) return SPHX_FAIL;

    const char *in = get_arg_token(argc, argv);
    if (!in) return SPHX_FAIL;

    /* sphinx2 exige token level=2 */
    if (parse_and_verify_token(in, 2, session8) != 0) return SPHX_FAIL;

    /* et produit token level=3 */
    char out[128];
    if (build_token(out, sizeof(out), 3, session8) != 0) return SPHX_SYSERR;

    printf("TOKEN=%s\n", out);
    return SPHX_OK;
}
