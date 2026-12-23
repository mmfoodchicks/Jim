#pragma once

class UWorld;

// "Validate traversal connectivity": from the start on foot to every depth and
// every kind of land this world has (Master GDD 4, worldgen step 4). It only
// says so in the log. Ground comes with the level, so a map that fails has to
// be mended in the editor. qr.Ways repeats it with the length of each way.
namespace QRWayCheck
{
	// Gives up after this many seconds and says what is left.
	void Run(UWorld* World, double Seconds, bool bList = false);
}
