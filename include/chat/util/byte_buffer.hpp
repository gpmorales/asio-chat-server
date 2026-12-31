#pragma once

#include <vector>

#include "../message/message.hpp"

/**
 * Copies a Message into one contiguous byte buffer: [Header bytes..., body bytes...]
 */
namespace chat::util {

	std::vector<std::uint8_t> buildServerMessageByteBuffer(const message::AnyMessage& message);

}
