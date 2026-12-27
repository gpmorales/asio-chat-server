#!/usr/bin/env bash
# Opens one connection to the server with netcat, then sends one chat Message
# (80-byte Header + body) for each line you type. Ctrl-D closes the connection.
#
# Usage: scripts/send_message.sh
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

# Writes one Message with body $1.
send_message() {
	local body=$1
	# Byte count, not character count, so non-ASCII text gets the right bodyLength
	local length
	length=$(printf '%s' "$body" | LC_ALL=C wc -c | tr -d ' ')

	le 0xCAFEBABE 4; zeros 4     # magicNumber + padding
	zeros 16                     # id
	zeros 16                     # roomId
	zeros 16                     # senderId
	le "$(date +%s)" 8           # createdAt
	le "$length" 8               # bodyLength
	zeros 8                      # reserved[6] + padding
	printf '%s' "$body"          # body
}

echo "Connected to $HOST:$PORT. Type a message, then press Enter. Ctrl-D quits." >&2
while IFS= read -r line; do
	send_message "$line"
done | nc "$HOST" "$PORT"
