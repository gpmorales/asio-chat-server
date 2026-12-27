#include "chat/util/uuid.hpp"

#include <boost/uuid/random_generator.hpp>

namespace chat::util {

	boost::uuids::uuid generateUuid() {
		static boost::uuids::random_generator uuidGenerator;
		return uuidGenerator();
	}

}
