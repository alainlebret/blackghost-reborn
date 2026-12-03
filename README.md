# blackghost-reborn

*Français ci-dessous.*

A practical work of the Unix system programming course at ENSICAEN, on
interprocess communication. An orchestrator, `sphinx`, runs four levels as
child processes (`fork` and `exec`), reads what they write, stops them after
a timeout, and passes each level the token written by the previous one:

| Level     | Topic          |
|-----------|----------------|
| `sphinx1` | signals        |
| `sphinx2` | pipes          |
| `sphinx3` | shared memory  |
| `sphinx4` | threads        |

**Status: skeleton.** The orchestrator and the protocol work; the four levels
are still stubs that write their token at once. The exercises themselves will
come later.

```sh
make
./sphinx        # menu: run one level, or chain the four levels
```

The protocol is in `include/sphinx_protocol.h`: on success, a level writes
exactly one line `TOKEN=<token>` and exits with 0; 1 means a wrong token or
order, 2 a system error, and 124 a timeout (3 s per level). The session is
passed in the `SPHINX_SESSION` environment variable.

The course and its examples: https://github.com/alainlebret/os

Licence: Apache 2.0 (see `LICENSE`).

---

## Français

Un travail pratique du cours de programmation système Unix de l'ENSICAEN,
sur la communication entre processus. Un orchestrateur, `sphinx`, lance
quatre niveaux dans des processus fils (`fork` et `exec`), lit ce qu'ils
écrivent, les arrête après un délai, et transmet à chaque niveau le jeton
écrit par le précédent : `sphinx1` (signaux), `sphinx2` (tubes), `sphinx3`
(mémoire partagée) et `sphinx4` (threads).

**État : squelette.** L'orchestrateur et le protocole fonctionnent ; les
quatre niveaux sont encore des ébauches qui écrivent leur jeton aussitôt.
Les exercices viendront plus tard.

```sh
make
./sphinx        # menu : lancer un niveau, ou enchaîner les quatre
```

Le protocole est décrit dans `include/sphinx_protocol.h`. Le cours et ses
exemples : https://github.com/alainlebret/os

Licence : Apache 2.0 (voir `LICENSE`).
