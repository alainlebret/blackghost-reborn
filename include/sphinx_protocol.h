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

/* include/sphinx_protocol.h
 *
 * Contrat minimal "Sphinx" v1.
 * - Un niveau sphinxN écrit exactement: "TOKEN=<...>\n" sur stdout en cas de succès.
 * - Codes retour normalisés.
 * - Session propagée par variable d'environnement SPHINX_SESSION.
 */
#ifndef SPHINX_PROTOCOL_H
#define SPHINX_PROTOCOL_H

#define _POSIX_C_SOURCE 200809L

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ----------- Exit codes ----------- */
enum {
    SPHX_OK               = 0,
    SPHX_FAIL             = 1,   /* échec fonctionnel (mauvais token, protocole, ordre) */
    SPHX_SYSERR           = 2,   /* erreur système (syscalls, pthread, shm, ...) */
    SPHX_TIMEOUT_EXITCODE = 124  /* timeout appliqué par le parent */
};

/* ----------- Constants ----------- */
#define SPHX_ENV_SESSION      "SPHINX_SESSION"
#define SPHX_TOKEN_PREFIX     "TOKEN="
#define SPHX_TOKEN_PREFIX_LEN 6

/* Timeout par niveau (secondes) */
#define SPHX_LEVEL_TIMEOUT_SEC 3

/* Longueurs attendues */
#define SPHX_SESSION_MIN_LEN 16
#define SPHX_SESSION_MAX_LEN 32

#define SPHX_TOKEN_MIN_LEN  24
#define SPHX_TOKEN_MAX_LEN  80

/* Caractères autorisés dans les tokens: [A-Za-z0-9._-] */
int sphx_is_valid_token(const char *s);

/* Récupère SPHINX_SESSION ; retourne 0 si OK, sinon -1. */
int sphx_get_session(char *out, size_t out_sz);

/* Génère une session aléatoire ASCII (A-Za-z0-9) ; retourne 0 si OK, sinon -1. */
int sphx_generate_session(char *out, size_t out_sz);

/* Parse une ligne "TOKEN=..." et extrait le token ; retourne 0 si OK, sinon -1. */
int sphx_parse_token_line(const char *line, char *out_token, size_t out_sz);

#ifdef __cplusplus
}
#endif

#endif /* SPHINX_PROTOCOL_H */
