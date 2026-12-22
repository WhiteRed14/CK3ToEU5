#include "LocationMapLoader.h"
#include "Log.h"
#include "PngRowReader.h"
#include <algorithm>
#include <array>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <sstream>
#include <memory>
#include <vector>

void EU5::LocationMapLoader::loadLocationMap(const commonItems::ModFilesystem& modFS,
	 const std::string& imageFileName,
	 const std::string& adjacenciesFileName,
	 const bool wrapX,
	 const std::string& riversFileName)
{
	Log(LogLevel::Info) << "-> Reading EU5's map for neighbours" << (riversFileName.empty() ? "" : " and rivers") << ".";
	colorNames.clear();
	touchingColors.clear();
	neighbours.clear();
	riverIndices.clear();
	riversRead = false;

	for (const auto& file: modFS.GetAllFilesInFolder("in_game/map_data/named_locations"))
	{
		if (file.extension() != ".txt")
			continue;
		std::ifstream colorFile(file);
		loadColors(colorFile);
	}
	if (colorNames.empty())
	{
		Log(LogLevel::Warning) << "in_game/map_data/named_locations has no location colours. Nobody will know their neighbours or rivers.";
		return;
	}

	const auto& imageFile = modFS.GetActualFileLocation("in_game/map_data/" + imageFileName);
	if (!imageFile)
	{
		Log(LogLevel::Warning) << "There is no in_game/map_data/" << imageFileName << ". Nobody will know their neighbours or rivers.";
		return;
	}
	std::ifstream image(*imageFile, std::ios::binary);
	std::ifstream rivers;
	if (!riversFileName.empty())
	{
		if (const auto& riversFile = modFS.GetActualFileLocation("in_game/map_data/" + riversFileName); riversFile)
			rivers.open(*riversFile, std::ios::binary);
		if (!rivers.is_open())
			Log(LogLevel::Warning) << "Could not open in_game/map_data/" << riversFileName << ". No location will have a river.";
	}
	if (!image.is_open() || !loadImages(image, rivers.is_open() ? &rivers : nullptr, wrapX))
		Log(LogLevel::Warning) << "Could not read " << imageFile->string() << ". Nobody will know their neighbours or rivers.";

	if (const auto& adjacenciesFile = modFS.GetActualFileLocation("in_game/map_data/" + adjacenciesFileName); adjacenciesFile)
	{
		std::ifstream adjacencies(*adjacenciesFile);
		loadAdjacencies(adjacencies);
	}

	Log(LogLevel::Info) << "<> " << neighbours.size() << " locations know their neighbours" << (riversRead ? ", " + std::to_string(riverIndices.size()) + " have a river" : "")
							  << ".";
}

void EU5::LocationMapLoader::loadColors(std::istream& theStream)
{
	// stockholm = dda910   # comments may follow, and whole lines may be comments
	std::string line;
	while (std::getline(theStream, line))
	{
		if (line.starts_with("\xEF\xBB\xBF")) // the first line of a UTF-8 file with a byte order mark
			line.erase(0, 3);
		if (const auto comment = line.find('#'); comment != std::string::npos)
			line.erase(comment);
		const auto equals = line.find('=');
		if (equals == std::string::npos)
			continue;

		std::stringstream nameStream(line.substr(0, equals));
		std::stringstream colorStream(line.substr(equals + 1));
		std::string name;
		std::string color;
		nameStream >> name;
		colorStream >> color;
		if (name.empty() || color.empty() || color.size() > 6 || color.find_first_not_of("0123456789abcdefABCDEF") != std::string::npos)
		{
			Log(LogLevel::Warning) << "Broken location colour line: " << line;
			continue;
		}
		colorNames.emplace(static_cast<uint32_t>(std::stoul(color, nullptr, 16)), name); // first one listed keeps a colour
	}
}

bool EU5::LocationMapLoader::loadImage(std::istream& theStream, const bool wrapX)
{
	return loadImages(theStream, nullptr, wrapX);
}

bool EU5::LocationMapLoader::loadImages(std::istream& locations, std::istream* rivers, const bool wrapX)
{
	touchingColors.clear();
	riverIndices.clear();
	riversRead = false;

	PngRowReader locationReader(locations);
	if (!locationReader.isOk())
	{
		Log(LogLevel::Warning) << "The location map can't be read: " << locationReader.getError() << ".";
		return false;
	}
	std::unique_ptr<PngRowReader> riverReader;
	if (rivers)
	{
		riverReader = std::make_unique<PngRowReader>(*rivers);
		if (!riverReader->isOk() || riverReader->getWidth() != locationReader.getWidth() || riverReader->getHeight() != locationReader.getHeight())
		{
			Log(LogLevel::Warning) << "The river map can't be read beside the location map"
										  << (riverReader->isOk() ? " (another size)" : ": " + riverReader->getError()) << ". No location will have a river.";
			riverReader.reset();
		}
	}
	const auto width = locationReader.getWidth();

	std::vector<uint32_t> rowColors;
	std::vector<uint32_t> priorRowColors;
	std::vector<uint32_t> riverRow;
	std::unordered_map<uint32_t, int> riverByColor; // location colour -> highest river index on it
	while (locationReader.nextRow(rowColors))
	{
		// Every pixel against the one to its right (and the last against the first, if the map wraps) and the one above.
		uint64_t lastPair = UINT64_MAX; // borders run along rows, so the same pair comes up many times in a row: skip the set
		const auto touch = [&](const uint32_t first, const uint32_t second) {
			const auto pair = static_cast<uint64_t>(std::min(first, second)) << 32 | std::max(first, second);
			if (pair != lastPair)
			{
				touchingColors.emplace(pair);
				lastPair = pair;
			}
		};
		for (uint32_t x = 0; x + 1 < width; ++x)
			if (rowColors[x] != rowColors[x + 1])
				touch(rowColors[x], rowColors[x + 1]);
		if (wrapX && width > 1 && rowColors[width - 1] != rowColors[0])
			touch(rowColors[width - 1], rowColors[0]);
		if (locationReader.getRowsRead() > 1)
			for (uint32_t x = 0; x < width; ++x)
				if (rowColors[x] != priorRowColors[x])
					touch(rowColors[x], priorRowColors[x]);

		if (riverReader)
		{
			if (!riverReader->nextRow(riverRow, true))
			{
				Log(LogLevel::Warning) << "The river map can't be read: " << riverReader->getError() << ". No location will have a river.";
				riverReader.reset();
				riverByColor.clear();
			}
			else
				for (uint32_t x = 0; x < width; ++x)
					if (riverRow[x] < 254) // 254 and 255: no river here
					{
						auto& highest = riverByColor.try_emplace(rowColors[x], -1).first->second;
						highest = std::max(highest, static_cast<int>(riverRow[x]));
					}
		}
		std::swap(rowColors, priorRowColors);
	}
	if (!locationReader.isOk())
	{
		Log(LogLevel::Warning) << "The location map can't be read: " << locationReader.getError() << ".";
		touchingColors.clear();
		return false;
	}

	nameTouches();
	if (riverReader)
	{
		riversRead = true;
		for (const auto& [color, index]: riverByColor)
			if (const auto& name = colorNames.find(color); name != colorNames.end())
				riverIndices.emplace(name->second, index);
	}
	return true;
}

void EU5::LocationMapLoader::nameTouches()
{
	// Colours without a location (EU5's map has none, but a mod's might) touch nothing we know.
	for (const auto pair: touchingColors)
	{
		const auto first = colorNames.find(static_cast<uint32_t>(pair >> 32));
		const auto second = colorNames.find(static_cast<uint32_t>(pair & 0xFFFFFFFF));
		if (first == colorNames.end() || second == colorNames.end())
			continue;
		loadNeighbourPair(first->second, second->second);
	}
	touchingColors.clear();
}

void EU5::LocationMapLoader::loadAdjacencies(std::istream& theStream)
{
	// From;To;Type;Through;start_x;start_y;stop_x;stop_y;Comment
	// messina;reggiocal;sea;strait_messina;8396;5518;8404;5519;xxx
	std::string line;
	while (std::getline(theStream, line))
	{
		if (line.starts_with("\xEF\xBB\xBF"))
			line.erase(0, 3);
		if (!line.empty() && line.back() == '\r')
			line.pop_back();
		if (line.empty() || line.starts_with('#') || line.starts_with("From;"))
			continue;
		std::stringstream lineStream(line);
		std::string from;
		std::string to;
		std::getline(lineStream, from, ';');
		std::getline(lineStream, to, ';');
		if (from.empty() || to.empty())
			continue;
		loadNeighbourPair(from, to);
	}
}

void EU5::LocationMapLoader::loadNeighbourPair(const std::string& first, const std::string& second)
{
	if (first == second)
		return;
	neighbours[first].emplace(second);
	neighbours[second].emplace(first);
}
