# QX-PROBE via MCP

Spécification officielle consultée le 29 novembre 2026. L’adresse [latest](https://modelcontextprotocol.io/specification/latest) renvoyait vers la [révision 2026-07-28](https://modelcontextprotocol.io/specification/2026-07-28). Le serveur prend en charge la [découverte par requête](https://modelcontextprotocol.io/specification/2026-07-28/server/discover) et l’[initialisation des clients antérieurs](https://modelcontextprotocol.io/specification/2025-11-25/basic/lifecycle), avec le transport [stdio](https://modelcontextprotocol.io/specification/2026-07-28/basic/transports/stdio).

Lancer depuis le dépôt avec Python 3 sur un système POSIX qui prend en charge `O_NOFOLLOW`.

```sh
python3 -I -B qx_probe_mcp.py --root ./examples
python3 scripts/mcp-selftest.py
```

Un client MCP lance la première commande en sous-processus. Le serveur échange un message JSON-RPC UTF-8 par ligne. Le test affiche les requêtes et réponses et sort avec le code 0 si toutes les vérifications passent.

| Outil | Entrée |
| --- | --- |
| `probe_source` | `source` contient le code C et `filename` donne un nom facultatif pour les diagnostics. |
| `probe_files` | `paths` contient de 1 à 16 chemins relatifs de fichiers `.c` ou `.h`, analysés ensemble. |
| `explain_rule` | `code` donne l’identifiant de la règle, par exemple `QX005`. |

Le serveur effectue une analyse statique en lecture seule, sans réseau. Chaque source est limitée à 256 Kio et chaque processus accepte jusqu’à 120 appels d’outils par minute. `probe_files` accepte les fichiers ordinaires sous `--root` et refuse les liens symboliques. La racine par défaut est le répertoire de lancement. Choisir une racine contenant les sources que le client est autorisé à lire et à traiter.

[Session réelle et extrait avant/après](mcp-session/README.md).
