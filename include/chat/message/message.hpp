#pragma once

#include <vector>
#include <boost/asio/buffer.hpp>
#include <boost/uuid/uuid.hpp>

// A Message is one unit of data sent between the server and a client.
//
// TCP (Transmission Control Protocol) carries only bytes, so a Message has two parts:
//   - Header: a fixed-size, trivially copyable struct. It is sent as raw bytes.
//   - Body:   a std::vector<std::uint8_t> of variable length. Its heap bytes, 'v.data()', are sent as-is.
//
// The receiver reads sizeof(Header) bytes first. Header::bodyLength then tells it
// how many body bytes to read next.

namespace chat::message {

	class ChatMessage {
		std::vector<uint8_t> content_{};
	public:

		// This forces clients to create fire-and-forget like messages, avoiding expensive and accidental copies
		// As for the body field, despite 'body' being a rvalue reference TYPE, the expression itself is named (lvalue)
		// We must cast it using 'std::move' so it becomes a 'rvalue expression' and the move ctor can be invoked by std::vector
		ChatMessage(std::vector<uint8_t>&& content) : content_(std::move(content)) {}

		const uint8_t* getBodyByteData() {
			return this->content_.data();
		}

		std::size_t getContentSize() const {
			return this->content_.size();
		}

		// Hand over to ASIO so on read() it will populate the roomId which this mutable buffer container encapsulates
		boost::asio::mutable_buffer contentBuffer(size_t contentSize) {
			content_.resize(contentSize);
			return boost::asio::buffer(content_.data(), content_.size());
		}
	};

	class JoinMessage {
		boost::uuids::uuid roomId_{};
	public:
		boost::asio::mutable_buffer roomIdBuffer() {
			return boost::asio::buffer(roomId_.begin(), roomId_.size());
		}
	};

	class LeaveMessage {
		boost::uuids::uuid roomId_{};
	public:
		boost::asio::mutable_buffer roomIdBuffer() {
			return boost::asio::buffer(roomId_.begin(), roomId_.size());
		}
	};

	class IdentifyMessage {
		std::string name_;
	public:
		boost::asio::mutable_buffer nameBuffer(size_t nameLength) {
			return boost::asio::buffer(name_.data(), nameLength);
		}
	};
}
