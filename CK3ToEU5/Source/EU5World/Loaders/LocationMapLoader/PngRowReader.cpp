#include "PngRowReader.h"
#include <algorithm>
#include <cstdlib>
#include <cstring>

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
	const auto size = row.size();
	switch (row[0])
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

struct EU5::PngRowReader::Inflater
{
	mz_stream_s stream{};
	bool open = false;
	~Inflater()
	{
		if (open)
			mz_inflateEnd(&stream);
	}
};

EU5::PngRowReader::PngRowReader(std::istream& theStream): stream(theStream), inflater(std::make_unique<Inflater>())
{
	readHeader();
}

EU5::PngRowReader::~PngRowReader() = default;

void EU5::PngRowReader::fail(const std::string& why)
{
	if (ok)
		error = why;
	ok = false;
}

bool EU5::PngRowReader::readHeader()
{
	std::array<unsigned char, 8> signature{};
	stream.read(reinterpret_cast<char*>(signature.data()), signature.size());
	if (!stream || std::memcmp(signature.data(), "\x89PNG\r\n\x1a\n", 8) != 0)
	{
		fail("it is not a PNG");
		return false;
	}
	// IHDR comes first; PLTE, if any, before the first IDAT. readNextDataChunk reads up to that IDAT and keeps it.
	return readNextDataChunk() || ok;
}

bool EU5::PngRowReader::readNextDataChunk()
{
	while (ok && stream)
	{
		std::array<unsigned char, 8> header{};
		stream.read(reinterpret_cast<char*>(header.data()), header.size());
		if (!stream)
		{
			fail("it ends without an IEND chunk");
			return false;
		}
		const auto length = readBigEndian(header.data());
		const std::string type(reinterpret_cast<const char*>(&header[4]), 4);
		chunk.resize(length);
		if (length > 0)
			stream.read(reinterpret_cast<char*>(chunk.data()), length);
		std::array<unsigned char, 4> crc{}; // not checked: the game reads the same file
		stream.read(reinterpret_cast<char*>(crc.data()), crc.size());
		if (!stream)
		{
			fail("it ends inside its " + type + " chunk");
			return false;
		}

		if (type == "IHDR")
		{
			if (length < 13)
			{
				fail("its IHDR chunk is too short");
				return false;
			}
			width = readBigEndian(chunk.data());
			height = readBigEndian(chunk.data() + 4);
			const int bitDepth = chunk[8];
			colorType = chunk[9];
			const int interlace = chunk[12];
			if (bitDepth != 8 || interlace != 0 || (colorType != 2 && colorType != 3 && colorType != 6) || width == 0 || height == 0)
			{
				fail("it is a kind of PNG we don't read (bit depth " + std::to_string(bitDepth) + ", colour type " + std::to_string(colorType) +
					  ", interlace " + std::to_string(interlace) + ")");
				return false;
			}
			bytesPerPixel = colorType == 2 ? 3 : colorType == 6 ? 4 : 1;
			row.assign(1 + static_cast<size_t>(width) * bytesPerPixel, 0);
			priorRow.assign(row.size(), 0);
		}
		else if (type == "PLTE")
		{
			palette.clear();
			for (size_t i = 0; i + 2 < chunk.size(); i += 3)
				palette.push_back(static_cast<uint32_t>(chunk[i]) << 16 | static_cast<uint32_t>(chunk[i + 1]) << 8 | chunk[i + 2]);
		}
		else if (type == "IDAT")
		{
			if (row.empty())
			{
				fail("its pixel data comes before its header");
				return false;
			}
			if (!inflater->open)
			{
				if (mz_inflateInit(&inflater->stream) != MZ_OK)
				{
					fail("inflate wouldn't start");
					return false;
				}
				inflater->open = true;
			}
			inflater->stream.next_in = chunk.data();
			inflater->stream.avail_in = static_cast<unsigned int>(chunk.size());
			return true;
		}
		else if (type == "IEND")
		{
			return false;
		}
	}
	return false;
}

bool EU5::PngRowReader::nextRow(std::vector<uint32_t>& colors, const bool rawIndices)
{
	if (!ok || rowsDone >= height)
		return false;

	// Inflate straight into the row until it's full, taking the next IDAT chunk whenever this one is used up.
	size_t rowFill = 0;
	while (rowFill < row.size())
	{
		if (dataEnded)
		{
			fail("its pixel data stops after " + std::to_string(rowsDone) + " of " + std::to_string(height) + " rows");
			return false;
		}
		auto& zStream = inflater->stream;
		zStream.next_out = &row[rowFill];
		zStream.avail_out = static_cast<unsigned int>(row.size() - rowFill);
		// Input left before this call. It can be 0: when the last row ended exactly where an IDAT chunk ran out, inflate is asked
		// for more with nothing to work on, and says MZ_BUF_ERROR. That's no error: the next chunk is fetched below.
		const auto inputBefore = zStream.avail_in;
		const auto status = mz_inflate(&zStream, MZ_SYNC_FLUSH);
		if (status != MZ_OK && status != MZ_STREAM_END && status != MZ_BUF_ERROR)
		{
			fail("its pixel data is broken (inflate says " + std::to_string(status) + ")");
			return false;
		}
		const auto produced = row.size() - rowFill - zStream.avail_out;
		rowFill += produced;
		if (status == MZ_STREAM_END)
			dataEnded = true;
		// Stuck: inflate had input and room for output, and made nothing of them. (Checked before the next chunk is fetched, which
		// refills avail_in.)
		if (status == MZ_BUF_ERROR && produced == 0 && inputBefore > 0)
		{
			fail("its pixel data is broken (inflate is stuck)");
			return false;
		}
		if (rowFill < row.size() && zStream.avail_in == 0 && !dataEnded && !readNextDataChunk())
		{
			fail("its pixel data stops after " + std::to_string(rowsDone) + " of " + std::to_string(height) + " rows");
			return false;
		}
	}

	if (!unfilterRow(row, priorRow, bytesPerPixel))
	{
		fail("it has an unknown row filter " + std::to_string(row[0]) + " in row " + std::to_string(rowsDone));
		return false;
	}
	colors.resize(width);
	for (uint32_t x = 0; x < width; ++x)
	{
		const auto* pixel = &row[1 + x * bytesPerPixel];
		if (colorType == 3)
			colors[x] = rawIndices ? pixel[0] : pixel[0] < palette.size() ? palette[pixel[0]] : 0;
		else
			colors[x] = static_cast<uint32_t>(pixel[0]) << 16 | static_cast<uint32_t>(pixel[1]) << 8 | pixel[2]; // alpha ignored
	}
	std::swap(row, priorRow);
	++rowsDone;
	return true;
}
