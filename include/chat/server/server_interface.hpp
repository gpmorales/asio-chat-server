#pragma once

namespace chat::server {

	class ServerInterface {

	public:
		virtual ~ServerInterface() = default;

		virtual void acceptClientSessions() = 0;
	};
}
