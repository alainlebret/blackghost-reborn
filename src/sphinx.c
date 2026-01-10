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

/* src/sphinx.c
 *
 * Orchestrateur: lance sphinx1..4 par fork+exec, capture stdout, applique un timeout,
 * et enchaîne les niveaux en passant --token.
 */
#define _POSIX_C_SOURCE 200809L

#include "sphinx_protocol.h"

#include <errno.h>
#include <signal.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <sys/types.h>
#include <time.h>
#include <unistd.h>
#include <fcntl.h>

/* ----------------- Helpers protocol (implémentation) ----------------- */

static int is_token_char(int c) {
    return (c >= 'a' && c <= 'z') ||
           (c >= 'A' && c <= 'Z') ||
           (c >= '0' && c <= '9') ||
           c == '.' || c == '_' || c == '-';
}

int sphx_is_valid_token(const char *s) {
    if (!s) return 0;
    size_t n = strlen(s);
    if (n < SPHX_TOKEN_MIN_LEN || n > SPHX_TOKEN_MAX_LEN) return 0;
    for (size_t i = 0; i < n; i++) {
        if (!is_token_char((unsigned char)s[i])) return 0;
    }
    return 1;
}

int sphx_get_session(char *out, size_t out_sz) {
    if (!out || out_sz == 0) return -1;
    const char *s = getenv(SPHX_ENV_SESSION);
    if (!s) return -1;
    size_t n = strlen(s);
    if (n < SPHX_SESSION_MIN_LEN || n > SPHX_SESSION_MAX_LEN) return -1;
    if (n + 1 > out_sz) return -1;
    memcpy(out, s, n + 1);
    return 0;
}

int sphx_generate_session(char *out, size_t out_sz) {
    if (!out || out_sz < (SPHX_SESSION_MIN_LEN + 1)) return -1;

    /* On génère 24 chars par défaut (dans [16..32]) */
    const size_t n = 24;
    if (out_sz < n + 1) return -1;

    /* Source d'aléa simple: /dev/urandom, sinon rand() seed time+pid */
    int fd = open("/dev/urandom", O_RDONLY);
    unsigned char buf[32];
    size_t got = 0;

    if (fd >= 0) {
        ssize_t r = read(fd, buf, n);
        close(fd);
        if (r == (ssize_t)n) got = n;
    }

    if (got != n) {
        unsigned seed = (unsigned)time(NULL) ^ (unsigned)getpid();
        srand(seed);
        for (size_t i = 0; i < n; i++) buf[i] = (unsigned char)(rand() & 0xFF);
    }

    static const char alphabet[] =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789";

    for (size_t i = 0; i < n; i++) {
        out[i] = alphabet[buf[i] % (sizeof(alphabet) - 1)];
    }
    out[n] = '\0';
    return 0;
}

int sphx_parse_token_line(const char *line, char *out_token, size_t out_sz) {
    if (!line || !out_token || out_sz == 0) return -1;

    if (strncmp(line, SPHX_TOKEN_PREFIX, SPHX_TOKEN_PREFIX_LEN) != 0) return -1;
    const char *p = line + SPHX_TOKEN_PREFIX_LEN;

    /* Copie jusqu'au \n ou \0 */
    size_t len = 0;
    while (p[len] && p[len] != '\n') len++;

    if (len + 1 > out_sz) return -1;

    memcpy(out_token, p, len);
    out_token[len] = '\0';

    return sphx_is_valid_token(out_token) ? 0 : -1;
}

/* ----------------- Exec + capture stdout + timeout ----------------- */

static volatile sig_atomic_t g_timed_out = 0;

static void on_alarm(int signo) {
    (void)signo;
    g_timed_out = 1;
}

/* Lit tout stdout du fils (pipe) dans un buffer, borne stricte. */
static int read_all_bounded(int fd, char *buf, size_t cap, size_t *out_len) {
    if (!buf || cap == 0) return -1;
    size_t n = 0;
    while (n + 1 < cap) {
        ssize_t r = read(fd, buf + n, cap - 1 - n);
        if (r > 0) {
            n += (size_t)r;
            continue;
        }
        if (r == 0) break; /* EOF */
        if (errno == EINTR) continue;
        return -1;
    }
    buf[n] = '\0';
    if (out_len) *out_len = n;
    return 0;
}

/* Lance un niveau:
 * - argv0: "./sphinxN" (chemin)
 * - token_in: NULL si sphinx1, sinon token
 * - token_out: récupère token suivant si succès
 *
 * Retourne l'exit code logique (0/1/2/124) du point de vue du parent.
 */
static int run_level(const char *prog, const char *token_in,
                     char *token_out, size_t token_out_sz) {
    int pfd[2] = {-1, -1};
    if (pipe(pfd) != 0) {
        perror("pipe");
        return SPHX_SYSERR;
    }

    pid_t pid = fork();
    if (pid < 0) {
        perror("fork");
        close(pfd[0]);
        close(pfd[1]);
        return SPHX_SYSERR;
    }

    if (pid == 0) {
        /* Child: stdout -> pipe write end */
        if (dup2(pfd[1], STDOUT_FILENO) < 0) _exit(SPHX_SYSERR);
        close(pfd[0]);
        close(pfd[1]);

        /* Build argv */
        char *argv[5];
        int i = 0;
        argv[i++] = (char *)prog;

        if (token_in) {
            argv[i++] = (char *)"--token";
            argv[i++] = (char *)token_in;
        }
        argv[i] = NULL;

        execv(prog, argv);
        _exit(SPHX_SYSERR);
    }

    /* Parent */
    close(pfd[1]);

    /* Timeout: alarm() + waitpid polling léger */
    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = on_alarm;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;
    if (sigaction(SIGALRM, &sa, NULL) != 0) {
        perror("sigaction");
        close(pfd[0]);
        return SPHX_SYSERR;
    }
    g_timed_out = 0;
    alarm(SPHX_LEVEL_TIMEOUT_SEC);

    char outbuf[4096];
    if (read_all_bounded(pfd[0], outbuf, sizeof(outbuf), NULL) != 0) {
        perror("read");
        close(pfd[0]);
        /* On attend le fils quand même */
    }
    close(pfd[0]);

    int status = 0;
    for (;;) {
        pid_t w = waitpid(pid, &status, WNOHANG);
        if (w == pid) break;
        if (w == 0) {
            if (g_timed_out) {
                /* kill + wait */
                kill(pid, SIGKILL);
                (void)waitpid(pid, &status, 0);
                alarm(0);
                return SPHX_TIMEOUT_EXITCODE;
            }
            /* petite pause */
            usleep(10 * 1000);
            continue;
        }
        if (w < 0) {
            if (errno == EINTR) continue;
            perror("waitpid");
            alarm(0);
            return SPHX_SYSERR;
        }
    }

    alarm(0);

    int code = SPHX_SYSERR;
    if (WIFEXITED(status)) code = WEXITSTATUS(status);
    else if (WIFSIGNALED(status)) code = SPHX_FAIL;

    if (code == SPHX_OK) {
        /* Parse token */
        if (token_out && token_out_sz > 0) {
            if (sphx_parse_token_line(outbuf, token_out, token_out_sz) != 0) {
                /* Succès annoncé mais protocole cassé -> fail */
                return SPHX_FAIL;
            }
        }
    }
    return code;
}

/* ----------------- UI minimal ----------------- */

static void print_menu(void) {
    puts("=== sphinx ===");
    puts("1) Lancer sphinx1 (signaux)");
    puts("2) Lancer sphinx2 (tubes)");
    puts("3) Lancer sphinx3 (memoire partagee)");
    puts("4) Lancer sphinx4 (threads)");
    puts("5) Enchainer 1->4");
    puts("0) Quitter");
    printf("> ");
    fflush(stdout);
}

static int read_choice(void) {
    char line[64];
    if (!fgets(line, sizeof(line), stdin)) return -1;
    return atoi(line);
}

/* ----------------- main ----------------- */

int main(int argc, char **argv) {
    (void)argc; (void)argv;

    char session[64];
    if (sphx_generate_session(session, sizeof(session)) != 0) {
        fprintf(stderr, "Erreur: session\n");
        return SPHX_SYSERR;
    }
    if (setenv(SPHX_ENV_SESSION, session, 1) != 0) {
        perror("setenv");
        return SPHX_SYSERR;
    }

    char t1[128] = {0};
    char t2[128] = {0};
    char t3[128] = {0};
    char t4[128] = {0};

    for (;;) {
        print_menu();
        int c = read_choice();
        if (c < 0) return SPHX_FAIL;
        if (c == 0) return 0;

        int rc = SPHX_FAIL;

        if (c == 1) {
            rc = run_level("./sphinx1", NULL, t1, sizeof(t1));
        } else if (c == 2) {
            rc = run_level("./sphinx2", t1[0] ? t1 : NULL, t2, sizeof(t2));
        } else if (c == 3) {
            rc = run_level("./sphinx3", t2[0] ? t2 : NULL, t3, sizeof(t3));
        } else if (c == 4) {
            rc = run_level("./sphinx4", t3[0] ? t3 : NULL, t4, sizeof(t4));
        } else if (c == 5) {
            rc = run_level("./sphinx1", NULL, t1, sizeof(t1));
            if (rc == 0) rc = run_level("./sphinx2", t1, t2, sizeof(t2));
            if (rc == 0) rc = run_level("./sphinx3", t2, t3, sizeof(t3));
            if (rc == 0) rc = run_level("./sphinx4", t3, t4, sizeof(t4));
        } else {
            puts("Choix invalide.");
            continue;
        }

        if (rc == SPHX_OK) {
            puts("OK");
        } else if (rc == SPHX_TIMEOUT_EXITCODE) {
            puts("ECHEC: timeout");
        } else if (rc == SPHX_SYSERR) {
            puts("ECHEC: erreur systeme");
        } else {
            puts("ECHEC");
        }
    }
}
