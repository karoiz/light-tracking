# Common part of build-to-bin and build-to-apk: finds or downloads the
# OpenWrt SDK and sets up its toolchain. Sourced by those scripts, not run.
#
# Settings (environment):
#   RELEASE    OpenWrt release           (default 25.12.6)
#   TARGET     target                    (default ath79)
#   SUBTARGET  subtarget                 (default generic)
#   SDK_ROOT   where SDKs are kept       (default ~/sdk)
#
# Subtargets of one target usually share the package architecture
# (e.g. all ath79 subtargets are mips_24kc), so one SDK serves them all.
#
# After sdk_setup:
#   REPO         root of this repository
#   SDK          SDK directory
#   ARCH         package architecture, e.g. mips_24kc
#   CC, STRIP    cross tools
#   STAGING_DIR  exported, the toolchain warns without it

RELEASE=${RELEASE:-25.12.6}
TARGET=${TARGET:-ath79}
SUBTARGET=${SUBTARGET:-generic}
SDK_ROOT=${SDK_ROOT:-$HOME/sdk}

SDK_URL=https://downloads.openwrt.org/releases/$RELEASE/targets/$TARGET/$SUBTARGET
SDK_PREFIX=openwrt-sdk-$RELEASE-$TARGET-${SUBTARGET}_

REPO=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)

######################################################

sdk_find()
{
  SDK=""
  if [ -d "$SDK_ROOT" ]
  then
    SDK=$(find "$SDK_ROOT" -mindepth 1 -maxdepth 1 -type d -name "$SDK_PREFIX*.Linux-x86_64" | head -n 1)
  fi
}

sdk_download()
{
  local name

  mkdir -p "$SDK_ROOT"

  # the SDK file name contains the gcc version, so take it from the list
  wget -O "$SDK_ROOT/sha256sums.part" "$SDK_URL/sha256sums"
  name=$(grep -o "$SDK_PREFIX[^ ]*\.Linux-x86_64\.tar\.zst" "$SDK_ROOT/sha256sums.part" | head -n 1)
  rm -f "$SDK_ROOT/sha256sums.part"
  if [ -z "$name" ]
  then
    echo "no SDK for $RELEASE $TARGET/$SUBTARGET at $SDK_URL"
    exit 1
  fi

  if [ ! -s "$SDK_ROOT/$name" ]
  then
    wget -O "$SDK_ROOT/$name.part" "$SDK_URL/$name"
    mv "$SDK_ROOT/$name.part" "$SDK_ROOT/$name"
  fi

  if ! tar -C "$SDK_ROOT" -xf "$SDK_ROOT/$name"
  then
    rm -f "$SDK_ROOT/$name"
    echo "broken $name removed, run again"
    exit 1
  fi
}

sdk_setup()
{
  local toolchain

  sdk_find
  if [ -z "$SDK" ]
  then
    sdk_download
    sdk_find
  fi
  if [ -z "$SDK" ]
  then
    echo "SDK for $RELEASE $TARGET/$SUBTARGET not found in $SDK_ROOT"
    exit 1
  fi

  toolchain=$(find "$SDK/staging_dir" -mindepth 1 -maxdepth 1 -type d -name 'toolchain-*' | head -n 1)
  CC=$(find "$toolchain/bin" -name '*-openwrt-linux-*gcc' | head -n 1)
  STRIP=${CC%gcc}strip
  if [ ! -x "$CC" ]
  then
    echo "no compiler found in $SDK"
    exit 1
  fi

  # package architecture from the SDK configuration, else from the toolchain
  # name (toolchain-mips_24kc_gcc-14.3.0_musl -> mips_24kc)
  ARCH=$(sed -n 's/^CONFIG_TARGET_ARCH_PACKAGES="\(.*\)"$/\1/p' "$SDK/.config" 2>/dev/null)
  if [ -z "$ARCH" ]
  then
    ARCH=$(basename "$toolchain")
    ARCH=${ARCH#toolchain-}
    ARCH=${ARCH%%_gcc-*}
  fi

  export STAGING_DIR="$SDK/staging_dir"
}
