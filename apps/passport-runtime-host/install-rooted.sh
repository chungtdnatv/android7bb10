#!/usr/bin/env bash
# Install this native probe through BB10's own package installer on a rooted
# device. Uses per-connection SSH compatibility options required by BB10 QNX.
set -euo pipefail

if [[ $# -ne 2 ]]; then
    echo "Usage: $0 <root-ssh-host> <package.bar>" >&2
    echo "Example: $0 root@192.168.0.235 build/out/AndroidRuntimeHost.bar" >&2
    exit 2
fi

host=$1
bar=$2
[[ -f "$bar" ]] || { echo "error: no such package: $bar" >&2; exit 1; }

ssh_opts=(
    -o ConnectTimeout=10
    -o StrictHostKeyChecking=accept-new
    -o HostKeyAlgorithms=+ssh-rsa
    -o PubkeyAcceptedAlgorithms=+ssh-rsa
    -o KexAlgorithms=+diffie-hellman-group14-sha1
    -c aes128-ctr
    -m hmac-sha1
)
if [[ -n "${IDENTITY_FILE:-}" ]]; then
    [[ -f "$IDENTITY_FILE" ]] || { echo "error: IDENTITY_FILE not found" >&2; exit 1; }
    ssh_opts+=(-i "$IDENTITY_FILE")
fi

remote=/tmp/AndroidRuntimeHost.bar
# -O selects the legacy SCP protocol; BB10's OpenSSH 6.2 may not provide SFTP.
# scp has no -m flag, so pass the MAC selection through its SSH -o option.
scp_opts=(
    -O
    -o ConnectTimeout=10
    -o StrictHostKeyChecking=accept-new
    -o HostKeyAlgorithms=+ssh-rsa
    -o PubkeyAcceptedAlgorithms=+ssh-rsa
    -o KexAlgorithms=+diffie-hellman-group14-sha1
    -o Ciphers=aes128-ctr
    -o MACs=hmac-sha1
)
if [[ -n "${IDENTITY_FILE:-}" ]]; then
    scp_opts+=(-i "$IDENTITY_FILE")
fi
scp "${scp_opts[@]}" "$bar" "$host:$remote"

output=$(ssh "${ssh_opts[@]}" "$host" \
    "/bin/ksh -c '. /base/scripts/sudtools.sh; sud_install_package_2 -T 600 -D -p $remote'" 2>&1) || true
if grep -q "Sucessfully installed" <<<"$output"; then
    ssh "${ssh_opts[@]}" "$host" "rm -f $remote"
    printf 'installed: %s on %s\n' "$(basename "$bar")" "$host"
else
    printf '%s\n' "$output" >&2
    echo "error: installation failed; $remote is left on the phone" >&2
    exit 1
fi
