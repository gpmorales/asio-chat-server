#!/usr/bin/env bash
# Sends one chat Message (80-byte Header + body) to the server with netcat.
#
# Usage: scripts/send_message.sh "hello"
#
# Header layout (sizeof(Message::Header) == 80, little-endian, as on this Mac):
#   offset  0: magicNumber  uint32  0xCAFEBABE   (+4 bytes padding)
#   offset  8: id           uuid    16 bytes
#   offset 24: roomId       uuid    16 bytes
#   offset 40: senderId     uuid    16 bytes
#   offset 56: createdAt    uint64
#   offset 64: bodyLength   size_t  (8 bytes)
#   offset 72: reserved[6]           (+2 bytes padding)
# If you change Message::Header, update this script.

set -euo pipefail

# Must match SERVER_PORT in src/server.cpp
HOST="localhost"
PORT=8080

body="${1:-hello}"

# Writes the number $1 as $2 little-endian bytes.
le() {
	local value=$1 count=$2 i
	for ((i = 0; i < count; i++)); do
		printf "\\x$(printf '%02x' $((value & 0xFF)))"
		value=$((value >> 8))
	done
}

# Writes $1 zero bytes.
zeros() {
	head -c "$1" /dev/zero
}

{
	le 0xCAFEBABE 4; zeros 4     # magicNumber + padding
	zeros 16                     # id
	zeros 16                     # roomId
	zeros 16                     # senderId
	le "$(date +%s)" 8           # createdAt
	le "${#body}" 8              # bodyLength
	zeros 8                      # reserved[6] + padding
	printf '%s' "$body"          # body
} | nc -w 1 "$HOST" "$PORT"
