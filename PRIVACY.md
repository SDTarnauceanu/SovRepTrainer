# Public package contents

The initial public package contains only the trainer's C++ and assembly source, its build script, documentation, repository settings, and a fresh release executable.

Game executables, save files, game logs, trainer logs, Steam manifests, local settings, credentials, old trainer binaries, object files and debug symbols are excluded. Runtime logs are created locally beside the trainer and are ignored by Git.

The release build omits debug symbols and normalizes compiler source paths. Its public files and embedded printable strings are checked for local user paths, account details, private network addresses and common secret patterns before upload. This is a content review, not a claim that any automated scan can prove the absence of all possible private data.

The repository owner's public GitHub account remains visible on GitHub. Personal contact details, local paths and account credentials are excluded from the distributed files.
