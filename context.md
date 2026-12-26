# Context: Async TCP Chat Room with Asio

## Goal

Build a chat room from scratch in C++ with Asio:
- One **server** program. It accepts TCP connections and keeps the set of connected clients (the room).
- Many **client** programs. Each one opens one TCP connection to the server.
- A client sends a line of text. The server sends that line to every other client.

The project is also a way to learn how TCP and networking work, step by step.

## Learner background

- Backend engineer. Strongest language: Java.
- Knows C, POSIX threads and mutexes.
- C++ refresher (repo `~/Desktop/cpp`): finished modules 1–10 (fundamentals, references/pointers, RAII, stack/heap, ownership/lifetime, move semantics, smart pointers, STL, templates, exceptions). Stopped halfway through module 11 (`std::thread`/`jthread`).
- Not done yet: mutexes, atomics, memory model. Teach them from scratch when the threading model comes up.
- Last lesson was a couple of weeks ago. Re-explain every concept briefly when it comes up; do not assume recall.
- New to: TCP/IP internals, the socket API, Asio.

## How to teach this project

- Work like a tutorial, one step at a time. Do not jump ahead.
- Write **no code** until the learner says so. Explain, draw diagrams, ask design questions.
- Explain networking from zero. Define every term (acronyms spelled out) before using it.
- Use clear ASCII diagrams with aligned columns.
- Keep answers brief. Answer only the question asked. No tangents.
- Small mechanical edits to notes: just do them, reply "Done."
- `NOTES.md` is the learner's notebook. Edit it only when asked.

## Covered so far (see NOTES.md)

- Section 1.1: layers (Link, Network/IP, Transport/TCP, Application), encapsulation (segment, packet, frame), user space vs kernel, system calls, file descriptors, kernel send/receive buffers, what Asio is and is not.
- Sections 1.2–1.6 (endpoints, what TCP is, TCP header, handshake/close, byte stream and framing): written, not reviewed yet.
- Section 2 (architecture) and Section 3 (objects: Server, Session, Room, Message, Client, plus 4 design questions): written, not reviewed yet.

## Environment

- macOS, Apple M4 Pro. Compiler: Apple clang, `-std=c++23`.
- IDE: CLion (free non-commercial license).
- Asio: Boost.Asio from Homebrew Boost 1.92.0, header-only.
  Include path: `/opt/homebrew/opt/boost/include` (`#include <boost/asio.hpp>`).
- Build (to be set up): CMake for CLion, or
  `clang++ -std=c++23 -Wall -Wextra -Wpedantic -I/opt/homebrew/opt/boost/include main.cpp -o server`

## Out of scope (until asked)

- HTTP / REST (cpp-httplib was used in a separate module).
- Connection lifetime with `shared_from_this` (wait until the learner reaches it).
