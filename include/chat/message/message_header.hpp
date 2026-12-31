#pragma once
#include <cstddef>

#include "message_type.hpp"

namespace chat::message {
	/**
	 * Trivially-copyable
	 */
	struct Header {
		constexpr static uint32_t MAGIC_NUMBER = 0xCAFEBABE;

		uint32_t magicNumber = MAGIC_NUMBER;
		size_t messageLength_{};
		MessageType messageType;
	};

}
