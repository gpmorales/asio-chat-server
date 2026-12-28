#pragma once

#include <memory>
#include <vector>
#include <boost/asio.hpp>


namespace chat {

	class SessionInterface  {

	public:

		virtual ~SessionInterface() = default;

		virtual void sendMessage(std::shared_ptr<const std::vector<uint8_t>> sharedMessageBuffer) = 0;

		//
		virtual void awaitIdentification() = 0;

		virtual boost::uuids::uuid getClientSessionId() const = 0;

	};
}
