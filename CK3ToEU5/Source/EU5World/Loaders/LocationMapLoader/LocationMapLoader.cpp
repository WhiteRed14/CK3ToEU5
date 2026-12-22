#include "LocationMapLoader.h"
#include "Log.h"
#include <algorithm>
#include <array>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <sstream>
#include <vector>

// miniz's inflate, as zip.c (commonItems' zip library, which CK3ToEU5lib links) compiles it. We can't include miniz.h here: it
// carries its implementation along and every function would be defined twice. So we declare the few pieces we use, exactly as
// miniz.h has them (mz_stream_s, mz_inflateInit, mz_inflate, mz_inflateEnd). zip.c is C, so the names are plain C names.
extern "C"
{
	struct mz_stream_s
	{
		const unsigned char* next_in;
		unsigned int avail_in;
		unsigned long total_in;
		unsigned char* next_out;
		unsigned int avail_out;
		unsigned long total_out;
		char* msg;
		void* state;
		void* (*zalloc)(void* opaque, size_t items, size_t size);
		void (*zfree)(void* opaque, void* address);
		void* opaque;
		int data_type;
		unsigned long adler;
		unsigned long reserved;
	};
	int mz_inflateInit(mz_stream_s* pStream);
	int mz_inflate(mz_stream_s* pStream, int flush);
	int mz_inflateEnd(mz_stream_s* pStream);
}

namespace
{
constexpr int MZ_OK = 0;
constexpr int MZ_STREAM_END = 1;
constexpr int MZ_SYNC_FLUSH = 2;
constexpr int MZ_BUF_ERROR = -5;

uint32_t readBigEndian(const unsigned char* bytes)
{
	return static_cast<uint32_t>(bytes[0]) << 24 | static_cast<uint32_t>(bytes[1]) << 16 | static_cast<uint32_t>(bytes[2]) << 8 |
			 static_cast<uint32_t>(bytes[3]);
}

// PNG's Paeth predictor: whichever of left, up and upper-left is closest to left + up - upper-left.
unsigned char paeth(const int left, const int up, const int upperLeft)
{
	const int estimate = left + up - upperLeft;
	const int toLeft = std::abs(estimate - left);
	const int toUp = std::abs(estimate - up);
	const int toUpperLeft = std::abs(estimate - upperLeft);
	if (toLeft <= toUp && toLeft <= toUpperLeft)
		return static_cast<unsigned char>(left);
	if (toUp <= toUpperLeft)
		return static_cast<unsigned char>(up);
	return static_cast<unsigned char>(upperLeft);
}

// Undoes a row's filter in place. row[0] is the filter type, the pixels follow; prior is the previous row, already unfiltered
// (all zeroes for the first row). bytesPerPixel is how far back "left" is.
bool unfilterRow(std::vector<unsigned char>& row, const std::vector<unsigned char>& prior, const size_t bytesPerPixel)
{
	const auto filter = row[0];
	const auto size = row.size();
	switch (filter)
	{
		case 0: // None
			return true;
		case 1: // Sub: plus the byte to the left
			for (size_t i = 1 + bytesPerPixel; i < size; ++i)
				row[i] = static_cast<unsigned char>(row[i] + row[i - bytesPerPixel]);
			return true;
		case 2: // Up: plus the byte above
			for (size_t i = 1; i < size; ++i)
				row[i] = static_cast<unsigned char>(row[i] + prior[i]);
			return true;
		case 3: // Average: plus the floor of the mean of left and above
			for (size_t i = 1; i < size; ++i)
			{
				const int left = i > bytesPerPixel ? row[i - bytesPerPixel] : 0;
				row[i] = static_cast<unsigned char>(row[i] + (left + prior[i]) / 2);
			}
			return true;
		case 4: // Paeth
			for (size_t i = 1; i < size; ++i)
			{
				const int left = i > bytesPerPixel ? row[i - bytesPerPixel] : 0;
				const int upperLeft = i > bytesPerPixel ? prior[i - bytesPerPixel] : 0;
				row[i] = static_cast<unsigned char>(row[i] + paeth(left, prior[i], upperLeft));
			}
			return true;
		default:
			return false;
	}
}
} // namespace

void EU5::LocationMapLoader::loadLocationMap(const commonItems::ModFilesystem& modFS,
	 const std::string& imageFileName,
	 const std::string& adjacenciesFileName,
	 const bool wrapX)
{
	Log(LogLevel::Info) << "-> Reading EU5's map for neighbours.";
	colorNames.clear();
	touchingColors.clear();
	neighbours.clear();

	for (const auto& file: modFS.GetAllFilesInFolder("in_game/map_data/named_locations"))
	{
		if (file.extension() != ".txt")
			continue;
		std::ifstream colorFile(file);
		loadColors(colorFile);
	}
	if (colorNames.empty())
	{
		Log(LogLevel::Warning) << "in_game/map_data/named_locations has no location colours. Nobody will know their neighbours' lands.";
		return;
	}

	if (const auto& imageFile = modFS.GetActualFileLocation("in_game/map_data/" + imageFileName); imageFile)
	{
		std::ifstream image(*imageFile, std::ios::binary);
		if (!image.is_open() || !loadImage(image, wrapX))
			Log(LogLevel::Warning) << "Could not read " << imageFile->string() << ". Nobody will know their neighbours' lands.";
	}
	else
	{
		Log(LogLevel::Warning) << "There is no in_game/map_data/" << imageFileName << ". Nobody will know their neighbours' lands.";
	}

	if (const auto& adjacenciesFile = modFS.GetActualFileLocation("in_game/map_data/" + adjacenciesFileName); adjacenciesFile)
	{
		std::ifstream adjacencies(*adjacenciesFile);
		loadAdjacencies(adjacencies);
	}

	Log(LogLevel::Info) << "<> " << neighbours.size() << " locations know their neighbours.";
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
	touchingColors.clear();

	std::array<unsigned char, 8> signature{};
	theStream.read(reinterpret_cast<char*>(signature.data()), signature.size());
	if (!theStream || std::memcmp(signature.data(), "\x89PNG\r\n\x1a\n", 8) != 0)
	{
		Log(LogLevel::Warning) << "The location map is not a PNG.";
		return false;
	}

	uint32_t width = 0;
	uint32_t height = 0;
	size_t bytesPerPixel = 0;
	int colorType = 0;
	std::vector<uint32_t> palette; // colour type 3 only

	std::vector<unsigned char> row;			  // the row being filled: filter byte, then pixels
	std::vector<unsigned char> priorRow;	  // the previous row, unfiltered
	std::vector<uint32_t> rowColors;			  // this row's pixels as 0xRRGGBB
	std::vector<uint32_t> priorRowColors;	  // and the previous row's
	size_t rowFill = 0;							  // how much of row is filled
	uint32_t rowsDone = 0;

	mz_stream_s stream{};
	bool streamOpen = false;
	bool streamEnded = false;
	std::vector<unsigned char> chunk;
	std::array<unsigned char, 65536> inflated{};

	// Every finished row: turn its bytes into colours, compare each pixel with the one to its right and the one above.
	const auto finishRow = [&]() -> bool {
		if (!unfilterRow(row, priorRow, bytesPerPixel))
		{
			Log(LogLevel::Warning) << "The location map has an unknown row filter " << static_cast<int>(row[0]) << " in row " << rowsDone << ".";
			return false;
		}
		for (uint32_t x = 0; x < width; ++x)
		{
			const auto* pixel = &row[1 + x * bytesPerPixel];
			if (colorType == 3)
				rowColors[x] = pixel[0] < palette.size() ? palette[pixel[0]] : 0;
			else
				rowColors[x] = static_cast<uint32_t>(pixel[0]) << 16 | static_cast<uint32_t>(pixel[1]) << 8 | pixel[2]; // alpha ignored
		}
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
		if (rowsDone > 0)
			for (uint32_t x = 0; x < width; ++x)
				if (rowColors[x] != priorRowColors[x])
					touch(rowColors[x], priorRowColors[x]);

		std::swap(row, priorRow);
		std::swap(rowColors, priorRowColors);
		rowFill = 0;
		++rowsDone;
		return true;
	};

	bool ok = true;
	while (ok && theStream)
	{
		std::array<unsigned char, 8> header{};
		theStream.read(reinterpret_cast<char*>(header.data()), header.size());
		if (!theStream)
			break;
		const auto length = readBigEndian(header.data());
		const std::string type(reinterpret_cast<const char*>(&header[4]), 4);
		chunk.resize(length);
		if (length > 0)
			theStream.read(reinterpret_cast<char*>(chunk.data()), length);
		std::array<unsigned char, 4> crc{}; // not checked: the game reads the same file
		theStream.read(reinterpret_cast<char*>(crc.data()), crc.size());
		if (!theStream)
		{
			Log(LogLevel::Warning) << "The location map ends inside its " << type << " chunk.";
			ok = false;
			break;
		}

		if (type == "IHDR")
		{
			if (length < 13)
			{
				ok = false;
				break;
			}
			width = readBigEndian(chunk.data());
			height = readBigEndian(chunk.data() + 4);
			const int bitDepth = chunk[8];
			colorType = chunk[9];
			const int interlace = chunk[12];
			if (bitDepth != 8 || interlace != 0 || (colorType != 2 && colorType != 3 && colorType != 6) || width == 0 || height == 0)
			{
				Log(LogLevel::Warning) << "The location map is a kind of PNG we don't read (bit depth " << bitDepth << ", colour type " << colorType
											  << ", interlace " << interlace << ").";
				ok = false;
				break;
			}
			bytesPerPixel = colorType == 2 ? 3 : colorType == 6 ? 4 : 1;
			row.assign(1 + static_cast<size_t>(width) * bytesPerPixel, 0);
			priorRow.assign(row.size(), 0);
			rowColors.assign(width, 0);
			priorRowColors.assign(width, 0);
		}
		else if (type == "PLTE")
		{
			palette.clear();
			for (size_t i = 0; i + 2 < chunk.size(); i += 3)
				palette.push_back(static_cast<uint32_t>(chunk[i]) << 16 | static_cast<uint32_t>(chunk[i + 1]) << 8 | chunk[i + 2]);
		}
		else if (type == "IDAT")
		{
			if (row.empty() || streamEnded)
				continue; // no header yet, or data after the end: ignore
			if (!streamOpen)
			{
				if (mz_inflateInit(&stream) != MZ_OK)
				{
					ok = false;
					break;
				}
				streamOpen = true;
			}
			stream.next_in = chunk.data();
			stream.avail_in = static_cast<unsigned int>(chunk.size());
			// Inflate this chunk's data piece by piece; every byte goes into the row being filled, every full row is finished.
			while (ok && !streamEnded)
			{
				stream.next_out = inflated.data();
				stream.avail_out = static_cast<unsigned int>(inflated.size());
				const auto status = mz_inflate(&stream, MZ_SYNC_FLUSH);
				if (status != MZ_OK && status != MZ_STREAM_END && status != MZ_BUF_ERROR)
				{
					Log(LogLevel::Warning) << "The location map's pixel data is broken (inflate says " << status << ").";
					ok = false;
					break;
				}
				const size_t produced = inflated.size() - stream.avail_out;
				for (size_t used = 0; used < produced && ok;)
				{
					const auto take = std::min(produced - used, row.size() - rowFill);
					std::memcpy(&row[rowFill], &inflated[used], take);
					rowFill += take;
					used += take;
					if (rowFill == row.size())
					{
						if (rowsDone >= height)
							break; // more data than rows: ignore the rest
						ok = finishRow();
					}
				}
				if (status == MZ_STREAM_END)
					streamEnded = true;
				if (stream.avail_in == 0 && produced < inflated.size())
					break; // this chunk is used up; the next IDAT carries on
				if (status == MZ_BUF_ERROR && produced == 0)
					break;
			}
		}
		else if (type == "IEND")
		{
			break;
		}
	}
	if (streamOpen)
		mz_inflateEnd(&stream);

	if (ok && rowsDone < height)
	{
		Log(LogLevel::Warning) << "The location map stops after " << rowsDone << " of its " << height << " rows.";
		ok = false;
	}
	if (!ok)
	{
		touchingColors.clear();
		return false;
	}
	nameTouches();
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
