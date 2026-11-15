# Local migration snapshot

- New branch: `nebby-pokemon-moon-switch`.
- Source base: `6626192` on `feature/hud-separation`.
- Scope: Switch source/tooling/docs, five native runtime integration files,
  Switch third-party notices, safe ignore rules, chat and this handoff.
- Unrelated desktop/Android/Pokopia/global-graphics work is intentionally left
  uncommitted and unmodified in the old working tree.
- Check run before commit: all 53 Switch Python/host tests passed.
- Staged-file audit excludes NRO/ELF/static/shared libraries, game-derived shader
  packs, game installation, save data, credentials and private build directories.
- Chat JSON validates; exact file hashes and sanitization scope are recorded in
  `chat-export-manifest.json`. Native import is documented but not performed
  against the live server. Not a backup of the entire OpenCode database.
- Accepted artifact/pack hashes are in `README.md`; private archive verification
  records and the latest v38 deployment evidence travel in the migration folder.
- No Gitea push from this session. A local Git commit/bundle is not evidence
  that the branch exists on the Gitea server. Run the README's push command
  yourself if you want network access instead of the offline Git bundle.

The exported chat can contain earlier user requests not to commit; the current
explicit migration request authorizes this local branch and commit. All other
preservation and hardware-test restrictions remain in effect.
