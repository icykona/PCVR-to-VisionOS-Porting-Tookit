#!/bin/sh
# Xcode build phase (project.yml): the module frameworks tools/xros_aot.sh made ($VXRT_LIBDIR/aot_fw) into the app's
# Frameworks folder, each signed with the app's identity before Xcode signs the app (translator/aot.c opens them with
# dlopen), and a game's ($VXRT_LIBDIR/game_fw: tools/xros_aot.sh with XROS_AOT_GAME=1, local only). Nothing there:
# nothing to do (the static registry has the modules).
set -e
src="$VXRT_LIBDIR/aot_fw"
dst="$TARGET_BUILD_DIR/$FRAMEWORKS_FOLDER_PATH"
mkdir -p "$dst"
rm -rf "$dst"/VXA_*.framework
id=${EXPANDED_CODE_SIGN_IDENTITY:--}
n=0
for f in "$src"/VXA_*.framework "$VXRT_LIBDIR"/game_fw/VXA_*.framework; do
    [ -d "$f" ] || continue
    ditto "$f" "$dst/$(basename "$f")"
    codesign --force --sign "$id" --timestamp=none --generate-entitlement-der "$dst/$(basename "$f")"
    n=$((n + 1))
done
echo "embed_aot_frameworks: $n frameworks signed with ${EXPANDED_CODE_SIGN_IDENTITY_NAME:-$id}"
# A visionOS shader set (XROS_SHADER_SET -> VXRT_SHADER_SET: a folder of <key>.metallib): into the app's
# bundle/shadercache, the read-only cache of the Skyrim start-up (main.m skyrimvr_start). Nothing set: nothing to do.
if [ -n "${VXRT_SHADER_SET:-}" ] && [ -d "$VXRT_SHADER_SET" ]; then
    sdst="$TARGET_BUILD_DIR/$UNLOCALIZED_RESOURCES_FOLDER_PATH/bundle/shadercache"
    rm -rf "$sdst"; mkdir -p "$sdst"
    ditto "$VXRT_SHADER_SET" "$sdst"
    echo "embed_aot_frameworks: shader set $(ls "$sdst" | wc -l | tr -d ' ') files from $VXRT_SHADER_SET"
fi
# Optional Visual C++ / runtime redist DLLs (XROS_REDIST_DIR -> VXRT_REDIST_DIR): embedded as bundle/redist.
if [ -n "${VXRT_REDIST_DIR:-}" ] && [ -d "$VXRT_REDIST_DIR" ]; then
    rdst="$TARGET_BUILD_DIR/$UNLOCALIZED_RESOURCES_FOLDER_PATH/bundle/redist"
    rm -rf "$rdst"; mkdir -p "$rdst"
    ditto "$VXRT_REDIST_DIR" "$rdst"
    echo "embed_aot_frameworks: redist $(ls "$rdst" | wc -l | tr -d ' ') files from $VXRT_REDIST_DIR"
fi
# Optional data-driven game manifest (XROS_GAME_CONFIG -> VXRT_GAME_CONFIG): embedded as bundle/game.json.
if [ -n "${VXRT_GAME_CONFIG:-}" ] && [ -f "$VXRT_GAME_CONFIG" ]; then
    gdst="$TARGET_BUILD_DIR/$UNLOCALIZED_RESOURCES_FOLDER_PATH/bundle/game.json"
    mkdir -p "$(dirname "$gdst")"
    ditto "$VXRT_GAME_CONFIG" "$gdst"
    echo "embed_aot_frameworks: game config from $VXRT_GAME_CONFIG"
fi
