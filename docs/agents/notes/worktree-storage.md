# Reviewing local storage

Run `python -B tools/worktree_report.py --base main` before retiring a checkout.
The report lists registered worktrees, ignored file counts and logical sizes.
Keep its output private. It contains local paths. Logical sizes exclude nested
repositories and links. They do not predict free space on a compressed volume
or account for shared physical files.

- Check the current writer, outstanding changes, commits outside the integration
  branch and the paths used by launchers and other worktrees. A merged commit
  alone says nothing about ignored files.
- Inspect the local files with `git status --short -uall` and
  `git ls-files --others --ignored --exclude-standard`. For special index
  flags, review `git ls-files -v`. Sparse checkouts can have absent paths by
  design. Preserve their configuration alongside any local archive.
- Keep saved campaigns, local art, source references and review recordings.
  Check temporary folders too. A staged player can contain a campaign save,
  and an ignored output directory can contain editable Blender models.
  Verify archived copies against the source before removing anything.
- Treat linked art folders and nested repositories separately. Do not
  recursively remove a checkout containing junctions. For a verified,
  unused checkout use `git worktree remove` without force. Keep the branch
  so the exact revision is available for recovery.
- Check compiler output by format. Both COFF object files and Wavefront
  models can use the `.obj` suffix. Check that generated Unreal intermediates
  are outside the installed binaries and that no build or editor is running.
- Verify the current player using `tools/placement/prepare_play.py --verify`
  with its installed and output paths. Check local art separately as
  described in [Verify the playable checkout](play-art.md).
