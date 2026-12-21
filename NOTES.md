# 16 — Async TCP Chat Room: Notes

Goal: build a chat room. One server program. Many client programs.
A client sends a line of text. The server sends that line to every other client.

---

## 1. Networking from zero

### 1.1 The layers, and who does what

#### A. Four layers, four jobs

Network software is split into layers. Each layer in this table is built on the layer above it.

| Layer          | Protocol                                                                                      | Problem it solves                                                                                                                                                | Address it uses                    |
|----------------|-----------------------------------------------------------------------------------------------|------------------------------------------------------------------------------------------------------------------------------------------------------------------|------------------------------------|
| 1.&nbsp;Link        | **Ethernet** (wired) or **Wi-Fi** (radio). Rules to send a frame between two devices on the same local network. | Gets a frame from your machine to the next device only (for example, your Wi-Fi router). It does not know about anything past that device.                       | MAC address, e.g. `a4:83:e7:12:9b:01` (fixed in the network card) |
| 2.&nbsp;Network     | **IP** (Internet Protocol). Rules to address and route a packet between any two machines on the internet. | Gets a packet from your machine to the destination machine, through many routers. Each router passes it one hop closer. IP does not promise delivery or order.  | IP address, e.g. `192.168.1.20`    |
| 3.&nbsp;Transport   | **TCP** (Transmission Control Protocol). Rules for a reliable, ordered byte stream between two programs. | Gets the bytes to the correct **program** on the destination machine. It resends lost bytes and puts bytes back in order, so the program gets a correct stream. | Port, e.g. `9000`                  |
| 4.&nbsp;Application | **Our chat protocol** (we design it). Rules for what the bytes mean.                          | Turns the byte stream into chat messages. Our rule: one line of text that ends in `\n` is one message.                                                           |                                    |

Each layer puts its own header in front of the unit from the layer above (encapsulation).
Each layer has its own name for its unit: segment (TCP), packet (IP), frame (Ethernet).
The receiver removes the headers in reverse order.

```
 Layer         Unit name                    What it looks like                                  Size
 ────────────  ──────────────────────────   ─────────────────────────────────────────────────   ─────────────────────
 Application   data                         ┌──────┐
                                            │ hi\n │                                            3 bytes
                                            └──────┘
 TCP           TCP segment                  ┌────────────┬──────┐
               (ports, seq, ack, flags)     │ TCP header │ hi\n │                               23 bytes
                                            └────────────┴──────┘
 IP            IP packet                    ┌───────────┬────────────┬──────┐
               (source IP, dest IP)         │ IP header │ TCP header │ hi\n │                   43 bytes
                                            └───────────┴────────────┴──────┘
 Ethernet      Ethernet frame               ┌─────────┬───────────┬────────────┬──────┬─────┐
               (source MAC, dest MAC, FSC)  │ Eth hdr │ IP header │ TCP header │ hi\n │ FCS │   61 bytes, on the wire
                                            └─────────┴───────────┴────────────┴──────┴─────┘
```

Routers between the two machines read only the Link and IP headers. They do not read the TCP header.
Only the two end machines handle TCP (at the kernel level).

> **⚠️ Why each header matters**
>
> Each layer adds a header because each layer has a different job, and the header carries the information for that job only.
> The headers nest like envelopes: the TCP segment goes inside the IP packet, and the IP packet goes inside the Ethernet / Wi-Fi frame.
> On the receiver, each layer reads only its own header, does its job, removes the header and passes the rest up to the next layer.
> So no layer needs to know how the other layers work. For example, TCP works the same on Wi-Fi and on Ethernet.
>
> **Tied together: a client sends `"hi\n"` to the chat server at `203.0.113.5:9000`.**
>
> | Header                   | Address it carries                         | What it gets the data to                                         |
> |--------------------------|--------------------------------------------|------------------------------------------------------------------|
> | Ethernet / Wi-Fi header  | dest MAC = the next router (or the server) | the next device on the local network                             |
> | IP header                | dest IP = `203.0.113.5`                    | the server **machine**, through every router on the way          |
> | TCP header               | dest port = `9000`                         | the chat server **program**, the one that listens on port 9000   |
> | Your data                | (none)                                     | the chat server code, which reads `"hi\n"` as one chat message   |
>
> On the server machine, the same data goes back up:
> 1. The network card sees its own MAC address in the frame header. It takes the frame and removes the frame header.
> 2. The kernel (IP) sees its own IP address, `203.0.113.5`, in the IP header. It keeps the packet and removes the IP header.
> 3. The kernel (TCP) sees port `9000` in the TCP header. It finds the socket of the program that listens on port 9000. It puts the bytes in that socket's receive buffer, in order.
> 4. The chat server program reads `"hi\n"` from its socket.
>
> If any address is wrong, the data stops at that layer: wrong MAC → wrong device, wrong IP → wrong machine, wrong port → no program receives it.

#### B. Who implements each layer on your Mac

```
 ┌────────────────────────────────────────────────────────────────────┐
 │ YOUR PROCESS  (user space)                                         │
 │                                                                    │
 │ Your code: Server, Session, Room              Layer 4: Application │
 │     │                                                              │
 │     ▼                                                              │
 │ Asio: C++ library, compiled into your program                      │
 └────────────────────────────────────────────────────────────────────┘
         │  system calls: socket, bind, listen, accept, connect,
         │                read, write, close, kevent
         ▼
 ┌────────────────────────────────────────────────────────────────────┐
 │ macOS KERNEL  (kernel space)                                       │
 │                                                                    │
 │ TCP: state for each connection:                 Layer 3: Transport │
 │      seq/ack numbers, send buffer, receive buffer,                 │
 │      resend timers, window                                         │
 │                                                                    │
 │ IP:  routing table, IP headers                    Layer 2: Network │
 │                                                                    │
 │ Network driver                                       Layer 1: Link │
 └────────────────────────────────────────────────────────────────────┘
         │
         ▼
 ┌────────────────────────────────────────────────────────────────────┐
 │ HARDWARE: network card (Wi-Fi / Ethernet)            Layer 1: Link │
 └────────────────────────────────────────────────────────────────────┘
```

A **system call** is a function call from your program into the kernel.
The kernel is the only code that can talk to the network card.
So every network operation in your program ends in a system call.

#### C. What "the kernel does TCP for you" means

For each connection, the kernel keeps a **send buffer** and a **receive buffer**.
Your program gets a **file descriptor** (an `int`, the same kind as for an open file). It names that connection.

```
 ┌─────────────────────── YOUR MACHINE ───────────────────────┐                          ┌────────────────────── REMOTE MACHINE ──────────────────────┐
 │                                                            │                          │                                                            │
 │   YOUR PROCESS                           YOUR KERNEL       │         NETWORK          │     REMOTE KERNEL                          REMOTE PROCESS  │
 │ ┌──────────────┐                    ┌────────────────────┐ │                          │ ┌────────────────────┐                    ┌──────────────┐ │
 │ │              │  write(fd,"hi\n")  │ SEND BUFFER        │ │                          │ │ RECEIVE BUFFER     │  read(fd, buf)     │              │ │
 │ │              │  ───────────────▶  │ "hi\n" stays here  │ │   ───── segments ────▶   │ │ bytes in order     │  ───────────────▶  │              │ │
 │ │              │   copy, return     │ until it is ACKed  │ │                          │ │                    │   copy out         │ listens      │ │
 │ │              │                    │                    │ │   ◀────── ACK ────────   │ │                    │                    │ on :9000     │ │
 │ │              │                    ├────────────────────┤ │                          │ ├────────────────────┤                    │              │ │
 │ │              │  read(fd, buf)     │ RECEIVE BUFFER     │ │                          │ │ SEND BUFFER        │  write(fd, ...)    │              │ │
 │ │              │  ◀───────────────  │ bytes in order     │ │   ◀──── segments ─────   │ │ bytes stay until   │  ◀───────────────  │              │ │
 │ │              │   copy out         │                    │ │   ─────── ACK ───────▶   │ │ they are ACKed     │   copy, return     │              │ │
 │ └──────────────┘                    └────────────────────┘ │                          │ └────────────────────┘                    └──────────────┘ │
 │                                                            │                          │                                                            │
 └────────────────────────────────────────────────────────────┘                          └────────────────────────────────────────────────────────────┘
```

Write side:
1. `write` copies your bytes into the send buffer and returns. The bytes are **not** sent yet, and they are not delivered yet.
2. The kernel cuts the buffer into segments and adds the TCP header, the IP header and the Ethernet / Wi-Fi frame header. The network card driver gives each frame to the network card, and the card sends it.
3. The kernel removes each byte from the send buffer only after the remote side ACKs it.
4. If the send buffer is full, `write` waits (blocking socket) or returns "would block" (non-blocking socket).

Read side:
1. The kernel puts arriving bytes into the receive buffer, in order, and ACKs them.
2. `read` copies the bytes that are ready into your buffer. It can return fewer bytes than you asked for.
3. If no bytes are ready, `read` waits (blocking socket) or returns "would block" (non-blocking socket).

Your program never sees: headers, sequence numbers, ACKs, retransmits or reordering.
Your program sees only: a stream of bytes in, a stream of bytes out, EOF and errors.

#### D. What Asio is, and what it is not

**Asio** is a C++ library in user space. It sits between your code and the socket system calls.

| Asio does                                                                 | Asio does NOT                                     |
|---------------------------------------------------------------------------|---------------------------------------------------|
| Wraps the file descriptor in C++ objects (`tcp::socket`, `tcp::acceptor`). Closes it in the destructor (RAII). | Implement TCP or IP. The kernel does that.        |
| Makes the system calls for you (`accept`, `connect`, `read`, `write`, `close`). | Know what your bytes mean.                        |
| Gives **asynchronous** operations: you start a read and give a callback. The call returns at once. | Split the stream into messages. Framing is your job (1.6). |
| Runs an event loop (`io_context`). On macOS it asks the kernel, with `kevent` (kqueue), which sockets are ready. Then it does the I/O and calls your callback. | Decide who gets a message. The `Room` is your job. |
| Reports errors as `error_code` values (EOF, connection reset ...).        | Retry or reconnect on its own.                    |

Without Asio, you would call the system calls directly and write the event loop yourself.
Asio gives you the same calls as portable C++, plus the event loop.

> My notes:
>
>

### 1.2 IP address, port, endpoint

- **IP address**: identifies a machine. Example: `127.0.0.1` (this machine, "localhost").
- **Port**: a 16-bit number (0–65535). It identifies one program on that machine. Example: `9000`.
- **Endpoint**: an IP address plus a port. Example: `127.0.0.1:9000`.
- **Socket**: the OS object that your program uses to send and receive on an endpoint.
  Your program holds a socket the same way it holds an open file.

One TCP connection is identified by four values (the 4-tuple):

```
 (client IP, client port)  ◀══════ one connection ══════▶  (server IP, server port)
 (127.0.0.1, 51234)                                          (127.0.0.1, 9000)
 (127.0.0.1, 51235)        ◀══════ another one ═════════▶   (127.0.0.1, 9000)
```

The server port is the same for all clients. The OS picks a different client port for each connection.
So the 4-tuples are different, and the OS can tell the connections apart.

> My notes:
>
>

### 1.3 What TCP is

**TCP = Transmission Control Protocol.** It runs on top of **IP (Internet Protocol)**.
IP alone delivers single packets with no promises: they can be lost, duplicated or out of order.
TCP adds these promises on top of IP:

| Property            | What it means                                                         | How TCP does it                     |
|---------------------|-----------------------------------------------------------------------|-------------------------------------|
| Connection-oriented | Both sides agree to talk before data flows.                           | 3-way handshake (1.5)               |
| Reliable            | Lost data is sent again.                                              | ACKs + retransmit on timeout        |
| Ordered             | Bytes arrive in the order you sent them.                              | Sequence numbers                    |
| Byte stream         | No message boundaries. You get bytes, not "messages".                 | (see 1.6)                           |
| Full duplex         | Both sides send and receive at the same time.                         | Each direction has its own sequence |
| Flow control        | A fast sender cannot flood a slow receiver.                           | Window field                        |

The other common transport is **UDP (User Datagram Protocol)**: no connection, no reliability, no order, but it keeps message boundaries.
A chat room needs every message, in order, so we use TCP.

> My notes:
>
>

### 1.4 The TCP header

Every TCP segment starts with this header. Minimum size: 20 bytes. One row = 32 bits.

```
 0                   1                   2                   3
 0 1 2 3 4 5 6 7 8 9 0 1 2 3 4 5 6 7 8 9 0 1 2 3 4 5 6 7 8 9 0 1
┌───────────────────────────────┬───────────────────────────────┐
│          Source Port          │       Destination Port        │
├───────────────────────────────┴───────────────────────────────┤
│                        Sequence Number                        │
├───────────────────────────────────────────────────────────────┤
│                     Acknowledgment Number                     │
├───────┬───────┬───────────────┬───────────────────────────────┤
│ Data  │ Rsrvd │C E U A P R S F│            Window             │
│Offset │       │W C R C S S Y I│                               │
│       │       │R E G K H T N N│                               │
├───────┴───────┴───────────────┼───────────────────────────────┤
│           Checksum            │        Urgent Pointer         │
├───────────────────────────────┴───────────────────────────────┤
│                    Options (0–40 bytes)                       │
├───────────────────────────────────────────────────────────────┤
│                         Data (payload)                        │
└───────────────────────────────────────────────────────────────┘
```

| Field                 | Purpose                                                                 |
|-----------------------|-------------------------------------------------------------------------|
| Source / Dest Port    | Which program on each machine.                                          |
| Sequence Number       | Position of the first data byte in this segment, inside the stream.    |
| Acknowledgment Number | "I received every byte before this number. Send this one next."         |
| Data Offset           | Header length, so the receiver knows where the data starts.            |
| Flags                 | SYN = open, ACK = ack number is valid, FIN = I finished sending, RST = abort, PSH = deliver now. |
| Window                | How many more bytes the receiver can accept now (flow control).        |
| Checksum              | Detects corrupted bytes.                                               |

You never build this header. The OS builds it. You need it to read the diagrams below and tools such as Wireshark.

> My notes:
>
>

### 1.5 Connection lifecycle

**Open: the 3-way handshake.**

```
        CLIENT                                         SERVER
          │                                              │  listening on port 9000
 connect()│                                              │
          │──── SYN       seq=100 ──────────────────────▶│
          │                                              │
          │◀─── SYN+ACK   seq=500  ack=101 ──────────────│
          │                                              │
          │──── ACK       seq=101  ack=501 ─────────────▶│
          │                                              │ accept() returns a NEW socket
    ══════╪══════════════ ESTABLISHED ═══════════════════╪══════
```

Each side picks a random start sequence number. Each side acknowledges the other side's number + 1.

**Data transfer.**

```
          │──── seq=101  data="hi\n" (3 bytes) ─────────▶│
          │◀─── ACK  ack=104 ────────────────────────────│  "I have bytes up to 103"
          │                                              │
          │──── seq=104  data="yo\n" ───── ✗ lost        │
          │        ... timeout, no ACK ...               │
          │──── seq=104  data="yo\n" (resend) ──────────▶│
          │◀─── ACK  ack=107 ────────────────────────────│
```

**Close: FIN in each direction.**

```
          │──── FIN ────────────────────────────────────▶│  client: "I finished sending"
          │◀─── ACK ─────────────────────────────────────│
          │                                              │  (server can still send)
          │◀─── FIN ─────────────────────────────────────│  server: "I finished sending"
          │──── ACK ────────────────────────────────────▶│
    ══════╪══════════════ CLOSED ════════════════════════╪══════
```

What your program sees:
- The other side closed normally → your read returns **end of file (EOF)**.
- The other side crashed or the network failed → your read or write returns an **error** (for example "connection reset").
- Either case means: remove this client from the room.

> My notes:
>
>

### 1.6 Byte stream: why we need framing

TCP keeps the order of bytes. TCP does not keep the boundaries of your sends.

```
 Client sends (2 writes):      "hello\n"      "how are you\n"

 Server can receive:
   read #1: "hello\nhow a"      ◀── 2 messages merged, second one cut
   read #2: "re you\n"

 or:
   read #1: "hel"
   read #2: "lo\nhow are you\n"
```

So the protocol must mark where each message ends. Two common methods:

```
 Delimiter:      h e l l o \n h o w   a r e   y o u \n
                           ▲                         ▲
                       end of msg               end of msg

 Length prefix:  [0005] h e l l o [000B] h o w   a r e   y o u
                  ▲                ▲
              5 bytes follow    11 bytes follow
```

**Our choice (start):** delimiter `\n`. One message = one line of text.
The receiver keeps a buffer. It reads bytes into the buffer and takes out each complete line.

> My notes:
>
>

---

## 2. Chat room architecture

### 2.1 Topology

```
   ┌──────────┐
   │ Client A │────────┐
   └──────────┘        │
                       │  TCP
   ┌──────────┐        ▼
   │ Client B │──▶ ┌────────────────────────┐
   └──────────┘    │         SERVER         │
                   │  ┌──────────────────┐  │
   ┌──────────┐    │  │      ROOM        │  │
   │ Client C │──▶ │  │ {A, B, C}        │  │
   └──────────┘    │  └──────────────────┘  │
                   └────────────────────────┘
```

- Clients connect only to the server. Clients never connect to each other.
- Each client has exactly one TCP connection.
- The server keeps the set of connected clients (the room).

### 2.2 Inside the server: one listening socket, many connection sockets

```
                           SERVER PROCESS
 ┌───────────────────────────────────────────────────────────────┐
 │                                                               │
 │   Listening socket  (0.0.0.0:9000)                            │
 │   ┌───────────────┐   accepts new connections only.           │
 │   │   ACCEPTOR    │   never sends or receives chat data.      │
 │   └───────┬───────┘                                           │
 │           │ each accept gives a NEW socket                    │
 │           ├───────────────┬───────────────┐                   │
 │           ▼               ▼               ▼                   │
 │   ┌──────────────┐ ┌──────────────┐ ┌──────────────┐          │
 │   │ Session A    │ │ Session B    │ │ Session C    │          │
 │   │ socket :51234│ │ socket :51235│ │ socket :51236│          │
 │   │ read buffer  │ │ read buffer  │ │ read buffer  │          │
 │   │ write queue  │ │ write queue  │ │ write queue  │          │
 │   └──────┬───────┘ └──────┬───────┘ └──────┬───────┘          │
 │          └────────────────┼────────────────┘                  │
 │                           ▼                                   │
 │                    ┌─────────────┐                            │
 │                    │    ROOM     │  set of active sessions    │
 │                    └─────────────┘                            │
 └───────────────────────────────────────────────────────────────┘
```

### 2.3 Message flow (broadcast)

```
 Client A          Session A           Room            Session B        Client B
    │                  │                 │                  │               │
    │── "hi\n" ───────▶│                 │                  │               │
    │                  │ read until \n   │                  │               │
    │                  │── deliver ─────▶│                  │               │
    │                  │   "A: hi"       │── enqueue ──────▶│               │
    │                  │                 │── enqueue ──▶ (Session C ...)    │
    │                  │                 │                  │── "A: hi\n" ─▶│
    │                  │ read next line  │                  │ write next    │
```

### 2.4 Session lifecycle

```
  accept()           join room          read/write loop           error or EOF
 ─────────▶ CONNECTED ─────────▶ IN ROOM ◀──────────────▶ IN ROOM ─────────────▶ LEFT ROOM ──▶ destroyed
```

> My notes:
>
>

---

## 3. Objects we need

Responsibilities only. No code yet.

| Object      | Side   | Owns                                      | Does                                                                 |
|-------------|--------|-------------------------------------------|----------------------------------------------------------------------|
| `Server`    | server | the acceptor (listening socket), the room | Accepts each new connection, creates a `Session`, accepts again.     |
| `Session`   | server | one connection socket, read buffer, write queue | Reads lines from its client. Writes queued lines to its client. Joins and leaves the room. |
| `Room`      | server | the set of active sessions                | `join`, `leave`, `deliver` (send one line to every other session).   |
| `Message`   | both   | one line of text                          | Holds one framed message.                                            |
| `Client`    | client | one connection socket                     | Connects. Reads the keyboard and sends lines. Reads lines from the server and prints them. |

Asio gives us these building blocks (we look at them in the next steps):

| Asio name               | Meaning                                                        |
|-------------------------|----------------------------------------------------------------|
| `asio::io_context`      | The event loop. It runs your callbacks when I/O finishes.      |
| `asio::ip::tcp::acceptor` | A listening socket.                                          |
| `asio::ip::tcp::socket` | A connection socket.                                           |
| `asio::ip::tcp::endpoint` | An IP address + port.                                        |

### Questions to answer before code

1. Who owns a `Session`? The `Server`, the `Room`, or the `Session` itself? What happens if it is destroyed while a read is still pending?
2. When does a `Session` leave the `Room`?
3. Why does a `Session` need a write **queue**, not one write buffer? (Hint: two clients send at the same moment.)
4. The `Client` waits for keyboard input and for server data at the same time. How does one program do both?

> My answers:
>
> 1.
> 2.
> 3.
> 4.

---

## 4. Glossary

| Term          | Meaning                                                         |
|---------------|-----------------------------------------------------------------|
| TCP           | Transmission Control Protocol. Reliable, ordered byte stream.   |
| IP            | Internet Protocol. Delivers packets between machines.           |
| UDP           | User Datagram Protocol. Unreliable, keeps message boundaries.   |
| Segment       | One TCP unit: TCP header + data.                                |
| Port          | 16-bit number that selects a program on a machine.             |
| Endpoint      | IP address + port.                                              |
| Socket        | OS object your program uses to send and receive.                |
| SYN / ACK / FIN | Header flags: open / acknowledge / finished sending.         |
| EOF           | End of file. The read result when the other side closed.        |
| Framing       | How the receiver finds where one message ends.                  |
| Listening socket | Socket that only accepts new connections.                    |
| Session       | Server object for one connected client.                         |
