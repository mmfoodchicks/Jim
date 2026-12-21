#pragma once

// "Join game" input rules, engine-free (Tools/Tests/join_address.cpp).
//
// Joining is by direct address: the host runs a listen server on UDP port
// 7777 and the guest types the host's IP or host name. There is no online
// service behind this, so there is no server list, no invites and no NAT
// traversal: over the internet the host must forward the port.
#include <string>

namespace QRJoinAddress
{
	constexpr int DefaultPort = 7777;

	inline std::string Trim(const std::string& In)
	{
		size_t A = 0, B = In.size();
		while (A < B && (In[A] == ' ' || In[A] == '\t' || In[A] == '\r' || In[A] == '\n')) ++A;
		while (B > A && (In[B - 1] == ' ' || In[B - 1] == '\t' || In[B - 1] == '\r' || In[B - 1] == '\n')) --B;
		return In.substr(A, B - A);
	}

	// Turns what the player typed into the address to travel to. False
	// with a line for the player when it cannot be an address. A typed
	// address is also a travel URL, so option characters are refused: a
	// pasted "host?Name=x" must not smuggle options in.
	inline bool Normalize(const std::string& Typed, std::string& Out, std::string& Error)
	{
		const std::string In = Trim(Typed);
		if (In.empty()) { Error = "Enter the host's address."; return false; }
		if (In.size() > 253) { Error = "That address is too long."; return false; }
		for (const char C : In)
		{
			const bool bOk = (C >= '0' && C <= '9') || (C >= 'a' && C <= 'z') || (C >= 'A' && C <= 'Z')
				|| C == '.' || C == '-' || C == ':' || C == '[' || C == ']' || C == '_';
			if (!bOk) { Error = "Use an IP address or a host name, like 192.168.1.20 or 192.168.1.20:7777."; return false; }
		}

		size_t Colons = 0;
		for (const char C : In) if (C == ':') ++Colons;
		const bool bBracketed = In[0] == '[';
		// A bare IPv6 address has several colons and no room for a port.
		if (Colons > 1 && !bBracketed) { Out = "[" + In + "]:" + std::to_string(DefaultPort); return true; }

		const size_t PortAt = bBracketed ? In.find("]:") : In.find(':');
		const bool bHasPort = PortAt != std::string::npos;
		if (bBracketed && In.find(']') == std::string::npos) { Error = "That address is missing its closing bracket."; return false; }
		if (!bHasPort) { Out = In + ":" + std::to_string(DefaultPort); return true; }

		const std::string Host = In.substr(0, PortAt + (bBracketed ? 1 : 0));
		const std::string Port = In.substr(PortAt + (bBracketed ? 2 : 1));
		if (Host.empty()) { Error = "Enter the host's address before the port."; return false; }
		long Value = 0;
		for (const char C : Port)
		{
			if (C < '0' || C > '9') { Value = -1; break; }
			Value = Value * 10 + (C - '0');
			if (Value > 65535) break;
		}
		if (Port.empty() || Value < 1 || Value > 65535) { Error = "The port must be a number from 1 to 65535."; return false; }
		Out = Host + ":" + std::to_string(Value);
		return true;
	}

	// The name a guest is saved under when the platform has no account id
	// (QRGuestRoster.h). Letters, digits, '-' and '_' only; 24 at most.
	inline std::string CleanName(const std::string& Typed)
	{
		std::string Out;
		for (const char C : Trim(Typed))
		{
			if (Out.size() >= 24) break;
			const bool bOk = (C >= '0' && C <= '9') || (C >= 'a' && C <= 'z') || (C >= 'A' && C <= 'Z') || C == '-' || C == '_';
			Out += bOk ? C : '_';
		}
		return Out;
	}

	enum class EFailure { CouldNotConnect, Refused, Lost };

	// The line the menu shows. Detail is the engine's own error text; it
	// is shown as given because it is often the only precise cause
	// ("Server full.", an out-of-date build).
	inline std::string FailureLine(EFailure Kind, const std::string& Detail)
	{
		std::string Line;
		switch (Kind)
		{
		case EFailure::CouldNotConnect:
			Line = "Could not reach the host. Check the address, that the host is in a game, and that port 7777 is open.";
			break;
		case EFailure::Refused:
			Line = "The host refused the connection.";
			break;
		case EFailure::Lost:
			Line = "Lost the connection to the host. The host may have left the game.";
			break;
		}
		const std::string Why = Trim(Detail);
		return Why.empty() ? Line : Line + " (" + Why + ")";
	}
}
