#pragma once

#include <vector>
#include <boost/uuid/uuid.hpp>

// A Message is one unit of data sent between the server and a client.
//
// TCP (Transmission Control Protocol) carries only bytes, so a Message has two parts:
//   - Header: a fixed-size, trivially copyable struct. It is sent as raw bytes.
//   - Body:   a std::vector<std::uint8_t> of variable length. Its heap bytes, 'v.data()', are sent as-is.
//
// The receiver reads sizeof(Header) bytes first. Header::bodyLength then tells it
// how many body bytes to read next.

namespace chat {

	class Message {

	public:

		struct Header {
			constexpr static uint32_t MAGIC_NUMBER = 0xCAFEBABE;

			uint32_t magicNumber = MAGIC_NUMBER;
			boost::uuids::uuid id{};
			boost::uuids::uuid roomId{};
			boost::uuids::uuid senderId{};
			std::uint64_t createdAt{};
			std::size_t bodyLength{};
			std::uint8_t reserved[6] {}; // padding
		};

		//static_assert(sizeof(Header) == 64); // Ensure size of header is always 64 bytes (a multiple of 8)

		// Since we defined a constructor with multiple args, the compiler will no longer write the default no-arg ctor
		// so Message m; will not compile, which we will need for the receiving end to put data into
		Message() = default;

		// This forces clients to create fire-and-forget like messages, avoiding expensive and accidental copies
		// Since header is trivially copyable, a move would simply perform a copy
		// As for the body field, despite 'body' being a rvalue reference TYPE, the expression itself is a lvalue
		// We must cast it using 'std::move' so it becomes a 'rvalue expression'  so the move constructor is invoked by std::vector
		Message(Header header, std::vector<uint8_t>&& body) : header_(header), body_(std::move(body)) {
			// Ensure the vector size is equal to what hte header bodyLength claims
			this->header_.bodyLength = this->body_.size();
		}

		Header getHeader() const {
			return this->header_;
		}

		const uint8_t* getBodyByteData() const {
			return this->body_.data();
		}

		std::size_t getBodySize() const {
			return this->body_.size();
		}

		std::size_t getTotalSize() const {
			return this->body_.size() + sizeof(Header);
		}

	private:
		Header header_{};
		std::vector<uint8_t> body_{};
	};
}
