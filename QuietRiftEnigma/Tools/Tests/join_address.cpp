// Run from QuietRiftEnigma: c++ -std=c++20 Tools/Tests/join_address.cpp -o /tmp/qr_join && /tmp/qr_join
#include "../../Source/QuietRiftEnigma/Public/QRJoinAddress.h"
#include <cassert>

int main()
{
	using namespace QRJoinAddress;
	std::string Out, Error;
	assert(Normalize("  192.168.1.20 ", Out, Error) && Out == "192.168.1.20:7777");
	assert(Normalize("192.168.1.20:7788", Out, Error) && Out == "192.168.1.20:7788");
	assert(Normalize("my-host.local", Out, Error) && Out == "my-host.local:7777");
	assert(Normalize("localhost:07777", Out, Error) && Out == "localhost:7777");
	assert(Normalize("fe80::1", Out, Error) && Out == "[fe80::1]:7777");
	assert(Normalize("[fe80::1]", Out, Error) && Out == "[fe80::1]:7777");
	assert(Normalize("[fe80::1]:9000", Out, Error) && Out == "[fe80::1]:9000");

	assert(!Normalize("", Out, Error) && !Error.empty());
	assert(!Normalize("   ", Out, Error));
	assert(!Normalize("10.0.0.5?Name=x", Out, Error));       // no smuggled travel options
	assert(!Normalize("10.0.0.5/Game/Maps/L", Out, Error));
	assert(!Normalize("ten zero", Out, Error));
	assert(!Normalize("10.0.0.5:", Out, Error));
	assert(!Normalize("10.0.0.5:0", Out, Error));
	assert(!Normalize("10.0.0.5:70000", Out, Error));
	assert(!Normalize("10.0.0.5:77a", Out, Error));
	assert(!Normalize(":7777", Out, Error));
	assert(!Normalize("[fe80::1", Out, Error));
	assert(!Normalize(std::string(300, 'a'), Out, Error));

	assert(CleanName("  Anna Lind ") == "Anna_Lind");
	assert(CleanName("a?b=c#d") == "a_b_c_d");
	assert(CleanName(std::string(40, 'x')).size() == 24);
	assert(CleanName("").empty());

	assert(FailureLine(EFailure::Lost, "").find("may have left") != std::string::npos);
	assert(FailureLine(EFailure::Refused, " Server full. ") == "The host refused the connection. (Server full.)");
	assert(FailureLine(EFailure::CouldNotConnect, "").find("7777") != std::string::npos);
	return 0;
}
