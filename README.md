# asio_server

An asynchronous TCP chat room server in C++23 with Boost.Asio. Clients connect over TCP and send framed
messages. The server relays each message to every other client in the room.

I built it to learn TCP from the socket up: kernel send and receive buffers, byte-stream framing, and
object lifetime with asynchronous callbacks.

See [`docs/architecture.html`](docs/architecture.html) for the architecture diagram (open it in a browser).

## How it works

One thread runs one `boost::asio::io_context` event loop. Every read, write and accept is asynchronous,
so a slow client never blocks the others.

| Object | File | Job |
|---|---|---|
| `Server` | `src/server.cpp` | Listens on port 8080 with `async_accept`. Makes a `ClientSession` for each connection. |
| `ClientSession` | `src/client_session.cpp` | Owns one client's socket. Reads messages from it and writes messages to it. |
| `Room` | `src/room.cpp` | Holds the connected sessions. Sends each message to every session except the sender. |
| `Message` | `include/chat/message/message.hpp` | A fixed 80-byte header plus a variable-length body. |

### Message framing

TCP is a byte stream with no message boundaries. Each message is a fixed header followed by a body:

| Offset | Field | Size |
|---|---|---|
| 0 | `magicNumber` (`0xCAFEBABE`) | 4 + 4 padding |
| 8 | `id` | 16 (UUID) |
| 24 | `roomId` | 16 (UUID) |
| 40 | `senderId` | 16 (UUID) |
| 56 | `createdAt` | 8 |
| 64 | `bodyLength` | 8 |
| 72 | `reserved` | 6 + 2 padding |
| 80 | body | `bodyLength` |

The session reads exactly 80 bytes, checks the magic number, then reads exactly `bodyLength` bytes.
A bad magic number closes the connection.

### Design points

- **One write at a time per socket.** Two writes in progress on one socket can interleave their bytes.
  Each session queues outgoing messages and starts the next `async_write` only when the previous one
  completes.
- **One shared buffer per broadcast.** `Room` serializes a message once into a
  `shared_ptr<const vector<uint8_t>>`. Every receiving session queues the same buffer.
- **Session lifetime.** `ClientSession` uses `enable_shared_from_this`. Each callback holds a
  `shared_ptr` to its session, so the session cannot be destroyed while a callback is pending.
- **Clean shutdown.** On EOF or an error, the session closes its socket and leaves the room. The last
  `shared_ptr` then destroys it.

## Build and run

Requires CMake 3.28+, a C++23 compiler, and Boost 1.92+ (header-only Asio and UUID).

```bash
brew install cmake boost
cmake -S . -B build
cmake --build build
./build/chat_server
```

The server listens on `localhost:8080`.

## Try it

`scripts/send_message.sh` opens a connection with `nc`. It sends one framed message for each line you type.

```bash
scripts/send_message.sh
```

Run it in two or more terminals. A line typed in one terminal goes to the others. The receiving terminals
print the raw bytes, so the binary header shows before the text.

## Not done yet

- A client identity message before chat messages.
- More than one room, chosen by `roomId`.

## Layout

```
include/chat/      headers: server, client_session, room, message, util/
src/               implementation and main.cpp
scripts/           send_message.sh test client
docs/              architecture diagram
notes/             diagrams from my design notes
NOTES.md           networking notes: TCP layers, handshake, framing
```
