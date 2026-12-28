# La bibliothèque externe

Gulliver garde une copie des textes de deux autres projets du Mac, pour que le bouton « Bibliothèque » y cherche :

| Source | Contenu | Lue dans |
|---|---|---|
| `tortuetech` | Référentiels de sécurité (ANSSI, NIST, RFC, textes européens) | Qdrant de Tortue Tech, collection `tortuetech_docs` |
| `mails` | Les mails de Robby | PostgreSQL de Robby |
| `articles` | Les articles de presse de Robby | PostgreSQL de Robby |

Les deux bases ne sont que lues. Les textes sont classés par le modèle de recherche de Gulliver et rangés dans
`externe/bibliotheque.db` du dossier de données (lisible par son seul propriétaire).

## Installer

1. Créer `externe/sources.json` dans le dossier de données :

   ```json
   {"tortuetech": {"url": "http://…:6333", "collection": "tortuetech_docs", "key_file": "…"},
    "robby": {"env_file": "…/robby.env"}, "oubliees": []}
   ```

   `key_file` contient un jeton Qdrant (JWT) limité à la lecture de cette collection. Aucun secret ne va dans ce fichier.
2. `bash macos/bibliotheque-externe/install.sh` : une mise à jour par heure, et à l'ouverture de session.

## Suivre, effacer, arrêter

```bash
build/macos-gulliver/bin/bibliotheque_externe etat build/gulliver-home
build/macos-gulliver/bin/bibliotheque_externe oublier build/gulliver-home mails   # efface la copie, et ne la refait plus
bash macos/bibliotheque-externe/install.sh --retirer
```

Pour recopier une source oubliée, la retirer de `oubliees`. Le journal est `externe/journal.log` : des comptes, jamais un texte ni
un titre. Le programme attend tant que le jeu Eux est ouvert ou que quelqu'un se sert de Gulliver. Si plus de la moitié d'une source
disparaît d'un coup, il ne retire rien et le dit.
