#!/bin/bash
# Renames an Omasnap tree to Laqta in place: file names, then every tracked
# text file. It is the one place the rename is defined, so syncing upstream is
# "rename upstream's tree with this script, then merge" (see AGENTS.md) and
# conflicts come only from real differences, not from the name.
#
# Kept as upstream wrote them: LICENSE and the font licenses (their notices),
# links to omacom/omasnap, the README's credit link, upstream's demo media and
# the project history. The fork's own files name Omasnap on purpose and are
# never touched. Running the script twice changes nothing.
set -euo pipefail

root="$(cd "$(dirname "$0")/.." && pwd)"
cd "$root"

# Every tracked path named after upstream, except its demo media.
while IFS= read -r -d '' path; do
    target="${path//omasnap/laqta}"
    mkdir -p -- "$(dirname -- "$target")"
    git mv -f -- "$path" "$target"
done < <(git ls-files -z -- '*omasnap*' ':!assets/omasnap.*')

# NUL-delimited so a path with spaces survives; -I skips binaries.
mapfile -d '' files < <(git grep -lIz -i -e omasnap -e omarchy-capture -- \
    ':!LICENSE' ':!assets/*.txt' ':!tools/' ':!plans/' ':!packaging/' \
    ':!NOTICE.md' ':!CLAUDE.md' || true)
if ((${#files[@]})); then
    # \x01..\x04 hold the protected spellings while the rest is renamed.
    sed -i \
        -e 's#omacom/omasnap#\x01#g' \
        -e 's#assets/omasnap\.#\x02#g' \
        -e 's#former `omasnap/` directory#\x03#g' \
        -e 's#\[Omasnap\](#\x04#g' \
        -e 's/omasnap/laqta/g; s/Omasnap/Laqta/g; s/OMASNAP/LAQTA/g' \
        -e 's#/omarchy-capture-#/laqta-capture-#g' \
        -e 's#\x01#omacom/omasnap#g' \
        -e 's#\x02#assets/omasnap.#g' \
        -e 's#\x03#former `omasnap/` directory#g' \
        -e 's#\x04#[Omasnap](#g' \
        -- "${files[@]}"
fi
