#ifndef EU5_PNG_ROW_READER_H
#define EU5_PNG_ROW_READER_H
#include <array>
#include <cstdint>
#include <istream>
#include <memory>
#include <string>
#include <vector>

/* Fork: reads a PNG one row at a time, so that EU5's 16384 x 8192 map pictures (400 MB unpacked as RGB) never sit in memory
 * whole. Supports what EU5 ships: 8 bits per channel, RGB (colour type 2), RGBA (6, alpha ignored) or a palette (3), not
 * interlaced. Inflating goes through miniz, which commonItems' zip library already carries (see PngRowReader.cpp).
 *
 *   PngRowReader reader(stream);
 *   if (!reader.isOk()) ...;              // not a PNG we read: the warning says why
 *   while (reader.nextRow(row)) ...;      // row[x] = 0xRRGGBB, or the palette index with rawIndices
 */

namespace EU5
{
class PngRowReader
{
  public:
	explicit PngRowReader(std::istream& theStream);
	~PngRowReader();
	PngRowReader(const PngRowReader&) = delete;
	PngRowReader& operator=(const PngRowReader&) = delete;

	[[nodiscard]] bool isOk() const { return ok; }
	[[nodiscard]] auto getWidth() const { return width; }
	[[nodiscard]] auto getHeight() const { return height; }
	[[nodiscard]] auto getRowsRead() const { return rowsDone; }
	[[nodiscard]] const auto& getError() const { return error; } // what went wrong, once isOk() is false

	// The next row: colours as 0xRRGGBB (a palette's colour for colour type 3), or with rawIndices the palette indices themselves.
	// false at the end of the picture or on a broken file (then isOk() says which).
	bool nextRow(std::vector<uint32_t>& colors, bool rawIndices = false);

  private:
	bool readHeader();
	bool readNextDataChunk(); // false at IEND or a broken file
	void fail(const std::string& why);

	std::istream& stream;
	bool ok = true;
	std::string error;
	uint32_t width = 0;
	uint32_t height = 0;
	int colorType = 0;
	size_t bytesPerPixel = 0;
	std::vector<uint32_t> palette;

	struct Inflater; // miniz's stream, kept out of the header
	std::unique_ptr<Inflater> inflater;
	std::vector<unsigned char> chunk;	  // the IDAT being inflated
	bool dataEnded = false;					  // inflate said the pixel data is complete
	std::vector<unsigned char> row;		  // filter byte, then the pixels
	std::vector<unsigned char> priorRow; // the previous row, unfiltered
	uint32_t rowsDone = 0;
};
} // namespace EU5

#endif // EU5_PNG_ROW_READER_H
