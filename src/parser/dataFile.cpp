/*=============================================================================
                                   LibPlot2D
                       Copyright Kerry R. Loux 2011-2016

                  This code is licensed under the GPLv2 License
                    (http://opensource.org/licenses/GPL-2.0).
=============================================================================*/

// File:  dataFile.cpp
// Date:  10/2/2012
// Auth:  K. Loux
// Desc:  Base class for data file classes.

// Standard C++ headers
#include <algorithm>
#include <cerrno>
#include <clocale>
#include <cstdlib>
#include <cstring>
#include <future>
#include <locale>
#include <thread>

#if defined(__has_include)
#if __has_include(<charconv>)
#include <charconv>
#endif
#endif

// Local headers
#include "lp2d/parser/dataFile.h"
#include "lp2d/gui/multiChoiceDialog.h"
#include "lp2d/gui/guiInterface.h"
#include "lp2d/utilities/dataset2D.h"

namespace LibPlot2D
{

//=============================================================================
// Class:			DataFile
// Function:		DataFile
//
// Description:		Constructor for DataFile class.
//
// Input Arguments:
//		fileName		= const wxString& file which this object represents
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
DataFile::DataFile(const wxString& fileName) : mFileName(fileName)
{
}

//=============================================================================
// Class:			DataFile
// Function:		Initialize
//
// Description:		Initializes with type-specific class.
//
// Input Arguments:
//		None
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
void DataFile::Initialize()
{
	mDelimiter = DetermineBestDelimiter();
	DoTypeSpecificLoadTasks();
	mDescriptions = GetCurveInformation(mHeaderLines, mScales,
		mNonNumericColumns);
}

//=============================================================================
// Class:			DataFile
// Function:		GetSelectionsFromUser
//
// Description:		Reads header info from the file and asks the user to
//					specify curves to plot.
//
// Input Arguments:
//		selectionInfo	= const SelectionData& indicating defaults
//
// Output Arguments:
//		selectionInfo	= const SelectionData& indicating user specified options
//
// Return Value:
//		bool, true for success, false otherwise
//
//=============================================================================
void DataFile::GetSelectionsFromUser(SelectionData &selectionInfo, wxWindow *parent)
{
	if (mDelimiter.IsEmpty())
	{
		wxMessageBox(_T("Could not find an appropriate delimiter."), _T("Error Parsing File"), wxICON_ERROR);
		return;
	}
	else if (mDescriptions.size() < 2)
	{
		wxMessageBox(_T("No plottable data found in file!"), _T("Error Generating Plot"), wxICON_ERROR);
		return;
	}

	MultiChoiceDialog dialog(parent, _T("Select data to plot:"), _T("Select Data"),
		wxArrayString(mDescriptions.begin() + 1, mDescriptions.end()), wxCHOICEDLG_STYLE,
		wxDefaultPosition, &selectionInfo.selections, &selectionInfo.removeExisting);
	if (dialog.ShowModal() == wxID_CANCEL)
	{
		selectionInfo.selections.Clear();
		return;
	}

	selectionInfo.selections = dialog.GetSelections();
	if (selectionInfo.selections.Count() == 0)
	{
		wxMessageBox(_T("No data selected for plotting!"), _T("Error Generating Plot"), wxICON_ERROR);
		return;
	}
	selectionInfo.removeExisting = dialog.RemoveExistingCurves();
}

//=============================================================================
// Class:			DataFile
// Function:		AdjustForSkippedColumns
//
// Description:		Adjusts the indices to account for columns that were not
//					displayed as allowable selections.  Index 0 is first data
//					column (not time column).
//
// Input Arguments:
//		selections	= const wxArrayInt&
//
// Output Arguments:
//		None
//
// Return Value:
//		wxArrayInt
//
//=============================================================================
wxArrayInt DataFile::AdjustForSkippedColumns(const wxArrayInt& selections) const
{
	wxArrayInt trueIndices;
	for (const auto& selection : selections)
		trueIndices.Add(AdjustForSkippedColumns(selection));

	assert(selections.size() == trueIndices.size());
	return trueIndices;
}

//=============================================================================
// Class:			DataFile
// Function:		AdjustForSkippedColumns
//
// Description:		Adjusts the indices to account for columns that were not
//					displayed as allowable selections.  Index 0 is first data
//					column (not time column).
//
// Input Arguments:
//		selectionIndex	= const unsigned int&
//
// Output Arguments:
//		None
//
// Return Value:
//		unsigned int
//
//=============================================================================
unsigned int DataFile::AdjustForSkippedColumns(const unsigned int &selectionIndex) const
{
	unsigned int column(0);
	unsigned int remaining(selectionIndex);
	while (true)
	{
		if (IsPlottableColumn(column))
		{
			if (remaining == 0)
				return column;
			--remaining;
		}
		++column;
	}
}

//=============================================================================
// Class:			DataFile
// Function:		IsPlottableColumn
//
// Description:		Checks if the user can select the specified column (i.e. it
//					contains numbers, and it isn't the time column).
//
// Input Arguments:
//		column	= const unsigned int&
//
// Output Arguments:
//		None
//
// Return Value:
//		bool
//
//=============================================================================
bool DataFile::IsPlottableColumn(const unsigned int& column) const
{
	return column != mTimeColumn
		&& mNonNumericColumns.Index(static_cast<int>(column)) == wxNOT_FOUND;
}

//=============================================================================
// Class:			DataFile
// Function:		Load
//
// Description:		Performs the actions necessary to load the file contents
//					into datasets.
//
// Input Arguments:
//		selectionInfo	= const SelectionData&
//
// Output Arguments:
//		None
//
// Return Value:
//		bool, true for success, false otherwise
//
//=============================================================================
bool DataFile::Load(const SelectionData &selectionInfo)
{
	const auto adjustedSelections(AdjustForSkippedColumns(selectionInfo.selections));
	mSelectedDescriptions = RemoveUnwantedDescriptions(mDescriptions, adjustedSelections);

	// Binary mode is much faster on Windows, and the parsers ignore the \r at the end of each line
	std::ifstream file(mFileName.mb_str(), std::ios::in | std::ios::binary);
	if (!file.is_open())
	{
		wxMessageBox(_T("Could not open file '") + mFileName + _T("'!"),
			_T("Error Reading File"), wxICON_ERROR);
		return false;
	}
	SkipLines(file, mHeaderLines);
	DoTypeSpecificProcessTasks();

	std::vector<std::vector<double>> rawData(GetRawDataSize(adjustedSelections.size()));
	wxString errorString;
	if (!ExtractData(file, adjustedSelections, rawData, mScales, errorString))
	{
		wxMessageBox(_T("Error during data extraction:\n") + errorString,
			_T("Error Reading File"), wxICON_ERROR);
		return false;
	}

	AssembleDatasets(rawData);

	return true;
}

//=============================================================================
// Class:			DataFile
// Function:		DetermineBestDelimiter
//
// Description:		Tries each delimiter in the list until finding the best
//					one for this file.
//
// Input Arguments:
//		None
//
// Output Arguments:
//		None
//
// Return Value:
//		wxString indicating the delimiter to use; wxEmptyString on failure
//
//=============================================================================
wxString DataFile::DetermineBestDelimiter() const
{
	std::string nextLine;
	wxArrayString delimitedLine, delimiterList(CreateDelimiterList());
	unsigned int columnCount(0);

	if (delimiterList.size() == 1)
		return delimiterList[0];
	std::ifstream file(mFileName.mb_str(), std::ios::in);
	if (!file.is_open())
	{
		wxMessageBox(_T("Could not open file '") + mFileName + _T("'!"),
			_T("Error Reading File"), wxICON_ERROR);
		return wxEmptyString;
	}

	while (std::getline(file, nextLine))
	{
		for (const auto& delimiter : delimiterList)// Try all delimiters until we find one that works
		{
			delimitedLine = ParseLineIntoColumns(nextLine, delimiter);
			if (delimitedLine.size() > 1)
			{
				// TODO:  This check could be more robust (what if header rows contain numberic label?)
				if (IsDataRow(delimitedLine)
					&& columnCount == delimitedLine.size())// Number of number columns == number of text columns
				{
					file.close();
					return delimiter;
				}
				else
					columnCount = delimitedLine.size();
			}
		}
	}

	file.close();
	return wxEmptyString;
}

//=============================================================================
// Class:			DataFile
// Function:		CreateDelimiterList
//
// Description:		Populates the list of delimiters to try when parsing this file.
//
// Input Arguments:
//		None
//
// Output Arguments:
//		None
//
// Return Value:
//		wxArrayString containing the list
//
//=============================================================================
wxArrayString DataFile::CreateDelimiterList() const
{
	// Don't use decimals because we're going to have those in regular numbers
	std::locale usersLocale = std::locale("");// get user's preferred locale settings
	wxChar point = std::use_facet< std::numpunct<wxChar>>(usersLocale).decimal_point();

	wxArrayString delimiterList;
	if (point != ',')
		delimiterList.Add(_T(","));

	if (point != '.')
		delimiterList.Add(_T("."));

	delimiterList.Add(_T(" "));
	delimiterList.Add(_T("\t"));
	delimiterList.Add(_T(";"));

	return delimiterList;
}

//=============================================================================
// Class:			DataFile
// Function:		GetCurveInformation
//
// Description:		Parses the file and assembles information for each column
//					based on the contents of the header rows.
//
// Input Arguments:
//		None
//
// Output Arguments:
//		headerLineCount		= unsigned int& number of lines making up this
//							  file's header
//		factors				= std::vector<double>& containing scaling factors
//		nonNumericColumns	= wxArrayInt&
//
// Return Value:
//		wxArrayString containing the descriptions
//
//=============================================================================
wxArrayString DataFile::GetCurveInformation(unsigned int &headerLineCount,
	std::vector<double> &factors, wxArrayInt &nonNumericColumns) const
{
	std::ifstream file(mFileName.mb_str(), std::ios::in);
	if (!file.is_open())
	{
		wxMessageBox(_T("Could not open file '") + mFileName + _T("'!"),
			_T("Error Reading File"), wxICON_ERROR);
		return mDescriptions;
	}

	std::string nextLine;
	wxArrayString delimitedLine, previousLines, names;
	while (std::getline(file, nextLine))
	{
		if (previousLines.size() >= headerLineCount)
		{
			delimitedLine = ParseLineIntoColumns(nextLine, mDelimiter);
			if (delimitedLine.size() > 1)
			{
				if (IsDataRow(delimitedLine))
				{
					names = GenerateNames(previousLines, delimitedLine, nonNumericColumns);
					headerLineCount = previousLines.size();
					if (names.size() == 0)
						names = GenerateDummyNames(delimitedLine, nonNumericColumns);
					factors.resize(names.size(), 1.0);
					file.close();
					return names;
				}
			}
		}
		previousLines.Add(DecodeText(nextLine));
	}

	names.Empty();
	file.close();
	return names;
}

//=============================================================================
// Class:			DataFile
// Function:		DecodeText
//
// Description:		Converts text from a file to a wxString.  Files containing
//					special characters are usually saved as UTF-8, but older
//					files may use Latin-1.
//
// Input Arguments:
//		s	= const std::string&
//
// Output Arguments:
//		None
//
// Return Value:
//		wxString
//
//=============================================================================
wxString DataFile::DecodeText(const std::string& s)
{
	// Some programs (i.e. Excel) mark the beginning of UTF-8 files
	const size_t start(s.compare(0, 3, "\xEF\xBB\xBF") == 0 ? 3 : 0);

	const wxString decoded(wxString::FromUTF8(s.data() + start, s.length() - start));
	if (decoded.IsEmpty() && s.length() > start)
		return wxString::From8BitData(s.data(), s.length());

	return decoded;
}

//=============================================================================
// Class:			DataFile
// Function:		ParseLineIntoColumns
//
// Description:		Parses a line read from a file.
//
// Input Arguments:
//		line		= const std::string&
//		delimiter	= const wxString&
//
// Output Arguments:
//		None
//
// Return Value:
//		wxArrayString
//
//=============================================================================
wxArrayString DataFile::ParseLineIntoColumns(const std::string& line,
	const wxString &delimiter) const
{
	return ParseLineIntoColumns(DecodeText(line), delimiter);
}

//=============================================================================
// Class:			DataFile
// Function:		ParseLineIntoColumns
//
// Description:		Parses the specified line into pieces based on encountering
//					the specified delimiting character (or characters).
//
// Input Arguments:
//		line		= wxString containing the line to parse
//		delimiter	= const wxString& specifying the characters to assume for
//					  delimiting columns
//
// Output Arguments:
//		None
//
// Return Value:
//		wxArrayString containing one item for every column contained in the
//		original line
//
//=============================================================================
wxArrayString DataFile::ParseLineIntoColumns(wxString line,
	const wxString &delimiter) const
{
	line.Trim();// Remove \r character from end of line (required for GTK, etc.)

	wxArrayString parsed;

	size_t start(0);
	size_t end(0);

	while (end != std::string::npos && start < line.length())
	{
		end = line.find(delimiter.c_str(), start);

		// If the next delimiting character is right next to the previous character
		// (empty string between), ignore it (that is to say, we treat consecutive
		// delimiters as one)
		// Changed 4/29/2012 - For some Baumuller data, there are no units, which
		// results in consecutive delimiters that should NOT be treated as one
		if (end == start && mIgnoreConsecutiveDelimiters)
		{
			++start;
			continue;
		}

		if (end == std::string::npos)
			parsed.Add(line.substr(start));
		else
			parsed.Add(line.substr(start, end - start));

		start = end + 1;
	}

	if (!mIgnoreConsecutiveDelimiters && !line.IsEmpty() && line.Last() == delimiter)
		parsed.Add(wxEmptyString);

	return parsed;
}

//=============================================================================
// Class:			DataFile
// Function:		GenerateNames
//
// Description:		Creates the first part of the plot name for generic files.
//
// Input Arguments:
//		previousLines	= const wxArrayString&
//		currentLine		= const wxArrayString&
//
// Output Arguments:
//		nonNumericColumns	= wxArrayInt&
//
// Return Value:
//		wxArrayString
//
//=============================================================================
wxArrayString DataFile::GenerateNames(const wxArrayString &previousLines,
	const wxArrayString &currentLine, wxArrayInt &nonNumericColumns) const
{
	int line;
	wxArrayString names;
	double value;
	for (line = previousLines.size() - 1; line >= 0; --line)
	{
		wxArrayString delimitedPreviousLine = ParseLineIntoColumns(
			previousLines[line].c_str(), mDelimiter);
		if (delimitedPreviousLine.size() != currentLine.size())
			break;

		bool prependText(true);
		for (const auto& entry : delimitedPreviousLine)
		{
			prependText = !StripQuotes(entry).ToDouble(&value);
			if (!prependText)
				break;
		}

		if (prependText)
		{
			for (unsigned int i = 0; i < delimitedPreviousLine.size(); ++i)
			{
				if (i == mTimeColumn)
				{
					if (line == static_cast<int>(previousLines.size() - 1))
						names.Insert(delimitedPreviousLine[i], 0);
					else
						names[0].Prepend(delimitedPreviousLine[i] + _T(", "));
					continue;
				}
				else if (!StripQuotes(currentLine[i]).ToDouble(&value))
				{
					nonNumericColumns.Add(i);
					continue;
				}

				if (names.size() < i + 1 - nonNumericColumns.size())
					names.Add(delimitedPreviousLine[i]);
				else
					names[i - nonNumericColumns.size()].Prepend(
						delimitedPreviousLine[i] + _T(", "));
			}
		}
	}

	return names;
}

//=============================================================================
// Class:			DataFile
// Function:		GenerateDummyNames
//
// Description:		Generates plot names for cases where no information was
//					provided by the data file.
//
// Input Arguments:
//		currentLine			= const wxArrayString&
//
// Output Arguments:
//		nonNumericColumns	= wxArrayInt&
//
// Return Value:
//		wxArrayString containing dummy names
//
//=============================================================================
wxArrayString DataFile::GenerateDummyNames(const wxArrayString &currentLine,
	wxArrayInt &nonNumericColumns) const
{
	unsigned int i;
	double value;
	wxArrayString names;
	for (i = 0; i < currentLine.size(); ++i)
	{
		if (!StripQuotes(currentLine[i]).ToDouble(&value))
		{
			nonNumericColumns.Add(i);
			continue;
		}

		names.Add(wxString::Format("[%i]", i));
	}

	return names;
}

//=============================================================================
// Class:			DataFile
// Function:		RemoveUnwantedDescriptions
//
// Description:		Returns an array of strings containing the desired descriptions.
//
// Input Arguments:
//		names	= const wxArrayString&
//		choices	= const wxArrayInt&
//
// Output Arguments:
//		None
//
// Return Value:
//		wxArrayString
//
//=============================================================================
wxArrayString DataFile::RemoveUnwantedDescriptions(const wxArrayString &names,
	const wxArrayInt &choices) const
{
	if (names.Count() == 0)
		return names;

	wxArrayString selectedNames;
	selectedNames.Add(names[0]);
	for (unsigned int i = 1; i < names.size(); ++i)
	{
		if (ArrayContainsValue(AdjustForSkippedColumns(i - 1), choices))
			selectedNames.Add(names[i]);
	}

	return selectedNames;
}

//=============================================================================
// Class:			DataFile
// Function:		GetRawDataSize
//
// Description:		Returns the size to use when allocating the raw data array.
//
// Input Arguments:
//		selectedCount	= const unsigned int& indicating number of curves the
//						  user selected to display
//
// Output Arguments:
//		None
//
// Return Value:
//		unsigned int
//
//=============================================================================
unsigned int DataFile::GetRawDataSize(const unsigned int &selectedCount) const
{
	return selectedCount + 1;// +1 for time data
}

//=============================================================================
// Class:			DataFile
// Function:		SelectColumns
//
// Description:		Determines which columns are required, and removes the scales of
//					the other columns.
//
// Input Arguments:
//		choices	= const wxArrayInt&
//		factors	= std::vector<double>&, for all descriptions
//
// Output Arguments:
//		factors	= std::vector<double>&, for the returned columns
//
// Return Value:
//		std::vector<unsigned int>, time column followed by the selected columns
//
//=============================================================================
std::vector<unsigned int> DataFile::SelectColumns(const wxArrayInt& choices,
	std::vector<double>& factors) const
{
	// Both the scales and the returned columns are in the order of the descriptions, which begin
	// with the time column and don't include skipped columns
	std::vector<unsigned int> columns(1, mTimeColumn);
	std::vector<double> newFactors(1, factors[0]);
	unsigned int column(0);
	for (std::vector<double>::size_type i = 1; i < factors.size(); ++column)
	{
		if (!IsPlottableColumn(column))
			continue;

		if (ArrayContainsValue(column, choices))
		{
			columns.push_back(column);
			newFactors.push_back(factors[i]);
		}
		++i;
	}
	factors = newFactors;

	return columns;
}

//=============================================================================
// Class:			DataFile
// Function:		ExtractData
//
// Description:		Parses the file and reads data into vectors.  Only extracts
//					the data the user selected for display.
//
// Input Arguments:
//		file		= std::ifstream& previously opened input stream to read from
//		choices		= const wxArrayInt& indicating the user's choices
//		factors		= std::vector<double>& containing the list of scaling factors
//
// Output Arguments:
//		rawData		= std::vector<std::vector<double>> containing the data
//		errorString	= wxString&
//
// Return Value:
//		bool, true for success, false otherwise
//
//=============================================================================
bool DataFile::ExtractData(std::ifstream &file, const wxArrayInt &choices,
	std::vector<std::vector<double>>& rawData, std::vector<double> &factors,
	wxString &errorString) const
{
	const std::vector<unsigned int> columns(SelectColumns(choices, factors));

	// Read large blocks instead of the entire file to limit the amount of memory required
	size_t blockSize(64 * 1024 * 1024);
	const auto start(file.tellg());
	file.seekg(0, std::ios::end);
	const auto remaining(file.tellg() - start);
	file.seekg(start);
	if (remaining >= 0 && static_cast<unsigned long long>(remaining) < blockSize)
		blockSize = static_cast<size_t>(remaining) + 1;// Extra byte so the end of the file is detected

	std::vector<char> buffer;
	size_t leftover(0);
	unsigned int lineNumber(mHeaderLines);
	bool endOfFile(false);
	while (!endOfFile)
	{
		buffer.resize(leftover + blockSize);
		file.read(buffer.data() + leftover, blockSize);
		const size_t size(leftover + static_cast<size_t>(file.gcount()));
		endOfFile = !file;

		// Only process complete lines; the rest is processed with the next block
		size_t completeSize(size);
		if (!endOfFile)
		{
			while (completeSize > 0 && buffer[completeSize - 1] != '\n')
				--completeSize;
		}

		for (const auto& block : ParseBlock(buffer.data(), buffer.data() + completeSize, columns))
		{
			for (std::vector<double>::size_type i = 0; i < columns.size(); ++i)
				rawData[i].insert(rawData[i].end(), block.values[i].begin(), block.values[i].end());
			lineNumber += block.lineCount;

			if (block.result == RowResult::NotANumber)
			{
				errorString.Printf("Failed to convert entry at row %u, column %u, to a number.",
					lineNumber, block.badColumn + 1);
				return false;
			}
			else if (block.result == RowResult::TooFewColumns)
			{
				if (!block.reachedEnd)
					wxMessageBox(_T("Terminating data extraction prior to reaching end-of-file."),
						_T("Column Count Mismatch"), wxICON_WARNING);
				return true;
			}
		}

		leftover = size - completeSize;
		std::copy(buffer.begin() + completeSize, buffer.begin() + size, buffer.begin());
	}

	return true;
}

//=============================================================================
// Class:			DataFile
// Function:		ParseBlock
//
// Description:		Reads numbers from part of a file.  Uses multiple threads if
//					there is enough text to make it worthwhile.
//
// Input Arguments:
//		begin	= const char*, start of a line
//		end		= const char*, end of a line (or of the file)
//		columns	= const std::vector<unsigned int>&
//
// Output Arguments:
//		None
//
// Return Value:
//		std::vector<ParsedLines>, in the same order as the text
//
//=============================================================================
std::vector<DataFile::ParsedLines> DataFile::ParseBlock(const char* begin,
	const char* end, const std::vector<unsigned int>& columns) const
{
	const size_t minimumSize(256 * 1024);// For each thread
	size_t threadCount(std::min<size_t>(std::max(std::thread::hardware_concurrency(), 1U),
		(end - begin) / minimumSize + 1));
	if (!mIgnoreConsecutiveDelimiters)
		threadCount = 1;// Requires ParseLineIntoColumns() for every line

	std::vector<std::future<ParsedLines>> futures;
	const char* partBegin(begin);
	for (size_t i = 1; i < threadCount; ++i)
	{
		const char* partEnd(std::max(partBegin, begin + (end - begin) / threadCount * i));
		partEnd = std::find(partEnd, end, '\n');
		if (partEnd != end)
			++partEnd;

		futures.push_back(std::async(std::launch::async, [this, partBegin, partEnd, &columns]()
		{
			return ParseLines(partBegin, partEnd, columns);
		}));
		partBegin = partEnd;
	}

	ParsedLines last(ParseLines(partBegin, end, columns));// Use this thread, too
	std::vector<ParsedLines> parts;
	for (auto& future : futures)
		parts.push_back(future.get());
	parts.push_back(std::move(last));

	return parts;
}

//=============================================================================
// Class:			DataFile
// Function:		ParseLines
//
// Description:		Reads numbers from the specified lines, until the end or until
//					there is a line that can't be used.  This is called from multiple
//					threads, so it must not show messages.
//
// Input Arguments:
//		begin	= const char*, start of a line
//		end		= const char*, end of a line (or of the file)
//		columns	= const std::vector<unsigned int>&
//
// Output Arguments:
//		None
//
// Return Value:
//		ParsedLines
//
//=============================================================================
DataFile::ParsedLines DataFile::ParseLines(const char* begin, const char* end,
	const std::vector<unsigned int>& columns) const
{
	ParsedLines lines;
	lines.values.resize(columns.size());

	// For each column in the file, the index of the value (or -1 if it isn't required)
	std::vector<int> valueIndices(*std::max_element(columns.begin(), columns.end()) + 1, -1);
	for (std::vector<unsigned int>::size_type i = 0; i < columns.size(); ++i)
		valueIndices[columns[i]] = static_cast<int>(i);

	// Only simple text can be read directly from the buffer
	const wxUniChar delimiter(mDelimiter.length() == 1 ? mDelimiter[0] : wxUniChar(0));
	const bool isSimple(mIgnoreConsecutiveDelimiters && delimiter.GetValue() != 0 && delimiter.IsAscii()
		&& strcmp(std::localeconv()->decimal_point, ".") == 0);
	const char delimiterCharacter(isSimple ? static_cast<char>(delimiter.GetValue()) : '\0');

	std::vector<double> row(columns.size());
	while (begin < end)
	{
		const void* newLine(std::memchr(begin, '\n', end - begin));
		const char* lineEnd(newLine ? static_cast<const char*>(newLine) : end);
		++lines.lineCount;

		if (!isSimple || !ParseSimpleLine(begin, lineEnd, delimiterCharacter, valueIndices, row))
		{
			lines.result = ParseAnyLine(std::string(begin, lineEnd), columns, row, lines.badColumn);
			if (lines.result != RowResult::OK)
			{
				lines.reachedEnd = !newLine;
				break;
			}
		}

		for (std::vector<double>::size_type i = 0; i < row.size(); ++i)
			lines.values[i].push_back(row[i]);

		if (!newLine)
			break;
		begin = lineEnd + 1;
	}

	return lines;
}

//=============================================================================
// Class:			DataFile
// Function:		ParseSimpleLine (static)
//
// Description:		Reads numbers directly from the text, without creating any
//					strings.  Only handles plain numbers.  ParseAnyLine() must be
//					used if this fails.
//
// Input Arguments:
//		begin			= const char*
//		end				= const char*
//		delimiter		= const char&
//		valueIndices	= const std::vector<int>&, for each column, the index
//						  in row, or -1 to skip the column
//
// Output Arguments:
//		row	= std::vector<double>&
//
// Return Value:
//		bool, true if all values were read
//
//=============================================================================
bool DataFile::ParseSimpleLine(const char* begin, const char* end, const char& delimiter,
	const std::vector<int>& valueIndices, std::vector<double>& row)
{
	if (begin < end && *(end - 1) == '\r')
		--end;

	for (const auto& index : valueIndices)
	{
		while (begin < end && *begin == delimiter)// Consecutive delimiters are treated as one
			++begin;
		if (begin == end)
			return false;

		const char* columnEnd(std::find(begin, end, delimiter));
		if (index >= 0 && !ParseNumber(begin, columnEnd, row[index]))
			return false;
		begin = columnEnd;
	}

	return true;
}

//=============================================================================
// Class:			DataFile
// Function:		ParseAnyLine
//
// Description:		Reads numbers from a line that may contain quotes, etc.
//
// Input Arguments:
//		line	= const std::string&
//		columns	= const std::vector<unsigned int>&
//
// Output Arguments:
//		row			= std::vector<double>&
//		badColumn	= unsigned int&, column that isn't a number
//
// Return Value:
//		RowResult
//
//=============================================================================
DataFile::RowResult DataFile::ParseAnyLine(const std::string& line,
	const std::vector<unsigned int>& columns, std::vector<double>& row, unsigned int& badColumn) const
{
	const wxArrayString parsed(ParseLineIntoColumns(line, mDelimiter));
	for (const auto& column : columns)
	{
		if (column >= parsed.size())
			return RowResult::TooFewColumns;
	}

	for (std::vector<unsigned int>::size_type i = 0; i < columns.size(); ++i)
	{
		if (!StripQuotes(parsed[columns[i]]).ToDouble(&row[i]))
		{
			badColumn = columns[i];
			return RowResult::NotANumber;
		}
	}

	return RowResult::OK;
}

//=============================================================================
// Class:			DataFile
// Function:		ParseNumber (static)
//
// Description:		Converts text to a number.  This is much faster than
//					wxString::ToDouble(), and gives the same results for plain numbers.
//
// Input Arguments:
//		begin	= const char*
//		end		= const char*
//
// Output Arguments:
//		value	= double&
//
// Return Value:
//		bool, true if all of the text was converted
//
//=============================================================================
bool DataFile::ParseNumber(const char* begin, const char* end, double& value)
{
	while (begin < end && *begin == ' ')
		++begin;
	if (end - begin > 1 && *begin == '+' && (*(begin + 1) == '.' || (*(begin + 1) >= '0' && *(begin + 1) <= '9')))
		++begin;

#ifdef __cpp_lib_to_chars
	const auto result(std::from_chars(begin, end, value));
	return result.ec == std::errc() && result.ptr == end;
#else// Older compilers (i.e. before GCC 11)
	char text[64];
	const size_t length(end - begin);
	if (length == 0 || length >= sizeof(text))
		return false;
	std::memcpy(text, begin, length);
	text[length] = '\0';

	char* textEnd;
	errno = 0;
	value = std::strtod(text, &textEnd);
	return errno == 0 && textEnd == text + length;
#endif
}

//=============================================================================
// Class:			DataFile
// Function:		ArrayContainsValue
//
// Description:		Determines whether or not the specified value is contained in
//					the specified array.
//
// Input Arguments:
//		value	= const int&
//		a		= const wxArrayInt&
//
// Output Arguments:
//		None
//
// Return Value:
//		bool, true for value found, false otherwise
//
//=============================================================================
bool DataFile::ArrayContainsValue(const int &value, const wxArrayInt &a) const
{
	for (const auto& entry : a)
	{
		if (entry == value)
			return true;
	}

	return false;
}

//=============================================================================
// Class:			DataFile
// Function:		AssembleDatasets
//
// Description:		Takes raw data in std::vector<double> format and populates
//					this object's data member with it.
//
// Input Arguments:
//		rawData		= const std::vector<std::vector<double>>
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
void DataFile::AssembleDatasets(
	const std::vector<std::vector<double>>& rawData)
{
	unsigned int i;
	for (i = 1; i < rawData.size(); ++i)
	{
		std::unique_ptr<Dataset2D> dataset;
		if (i == 1)
		{
			dataset = std::make_unique<Dataset2D>(rawData[0].size());
			std::copy(rawData[0].begin(), rawData[0].end(), dataset->GetX().begin());
			dataset->MultiplyXData(mScales[0]);
		}
		else
			dataset = std::make_unique<Dataset2D>(*mData[0]);

		std::copy(rawData[i].begin(), rawData[i].end(), dataset->GetY().begin());
		*dataset *= mScales[i];
		mData.push_back(std::move(dataset));
	}
}

//=============================================================================
// Class:			DataFile
// Function:		SkipLines
//
// Description:		Reads and discards the specified number of lines from
//					the file.
//
// Input Arguments:
//		file	= std::ifstream&
//		count	= const unsigned int&
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
void DataFile::SkipLines(std::ifstream &file, const unsigned int &count)
{
	std::string nextLine;
	unsigned int i;
	for (i = 0; i < count; ++i)
		std::getline(file, nextLine);
}

//=============================================================================
// Class:			DataFile
// Function:		IsDataRow
//
// Description:		Checks to see if the input array could be a valid data row.
//
// Input Arguments:
//		list	= const wxArrayString&
//
// Output Arguments:
//		None
//
// Return Value:
//		bool
//
//=============================================================================
bool DataFile::IsDataRow(const wxArrayString &list) const
{
	unsigned int j;
	for (j = 0; j < list.size(); ++j)
	{
		if (j != mTimeColumn)
			continue;

		if (!mTimeFormat.IsEmpty())
		{
			bool formatOK;
			GetTimeValue(list[j], mTimeFormat, wxEmptyString, &formatOK);
			return formatOK;
		}

		double value;
		if (!list[j].IsEmpty() && StripQuotes(list[j]).ToDouble(&value))
			return true;
	}

	return false;
}

//=============================================================================
// Class:			DataFile
// Function:		GetNextTimeFormatDelimiter
//
// Description:		Returns the next non-duration specifier in the string.
//
// Input Arguments:
//		format	= const wxString&
//
// Output Arguments:
//		None
//
// Return Value:
//		wxChar
//
//=============================================================================
wxChar DataFile::GetNextTimeFormatDelimiter(const wxString& format)
{
	for (const auto& c : format)
	{
		if (GetTimeScalingFactor(wxString(1, c)) == 0.0)
			return c;
	}

	return wxChar(0);
}

//=============================================================================
// Class:			DataFile
// Function:		GetTimeValue
//
// Description:		Converts the time string with the given format into the
//					specified units.  Converts to seconds first, then applies
//					a scaling factor.
//					Will recognize (case insensitive) H as hour, m as minute,
//					s as second and x as millisecond.
//					Same formatting is assummed between delimiters (i.e. hm:s
//					is interpreted as h:s).
//
// Input Arguments:
//		timeString	= const wxString&
//		timeFormat	= const wxString& (i.e. something like hh:mm:ss)
//		timeUnits	= const wxString& (i.e. something like msec or hours)
//
// Output Arguments:
//		None
//
// Return Value:
//		double
//
//=============================================================================
double DataFile::GetTimeValue(const wxString &timeString,
	const wxString &timeFormat, const wxString &timeUnits, bool* conversionSuccessful) const
{
	double factor;
	if (!GuiInterface::UnitStringToFactor(timeUnits, factor))
		factor = 1.0;

	unsigned int formatStart(0), timeStart(0);
	double time(0.0);
	while (true)
	{
		wxChar delimiter(GetNextTimeFormatDelimiter(timeFormat.Mid(formatStart)));
		unsigned int formatCount(timeFormat.Mid(formatStart).Find(delimiter));
		unsigned int timeCount(timeString.Mid(timeStart).Find(delimiter));
		if (conversionSuccessful)
			*conversionSuccessful = true;
		double value;
		if (!timeString.Mid(timeStart, timeCount).ToDouble(&value))
		{
			if (conversionSuccessful)
				*conversionSuccessful = false;
			value = 0.0;
		}
		value *= GetTimeScalingFactor(timeFormat.Mid(formatStart, 1));

		// TODO:  Handle rollovers (i.e. going from 23:59:59 to 00:00:00)
		time += value;
		if (static_cast<int>(formatCount) == wxNOT_FOUND ||
			static_cast<int>(timeCount) == wxNOT_FOUND)
			break;

		formatStart += formatCount + 1;
		timeStart += timeCount + 1;
	}

	return time * factor;
}

//=============================================================================
// Class:			DataFile
// Function:		StripQuotes
//
// Description:		If the string is enclosed in quotes, returns the string sans
//					quotes.
//
// Input Arguments:
//		s	= const wxString&
//
// Output Arguments:
//		None
//
// Return Value:
//		wxString
//
//=============================================================================
wxString DataFile::StripQuotes(const wxString& s)
{
	if ((s[0] == wxChar('"') && s.Mid(s.length() - 1) == wxChar('"')) ||
		(s[0] == wxChar('\'') && s.Mid(s.length() - 1) == wxChar('\'')))
		return s.Mid(1, s.length() - 2);
	return s;
}

//=============================================================================
// Class:			DataFile
// Function:		GetTimeScalingFactor
//
// Description:		Returns the proper scaling factor for the specified
//					format code.
//
// Input Arguments:
//		format	= const wxString&
//
// Output Arguments:
//		None
//
// Return Value:
//		double
//
//=============================================================================
double DataFile::GetTimeScalingFactor(const wxString &format)
{
	if (format.CmpNoCase(_T("H")) == 0)// Hour
		return 3600.0;
	else if (format.CmpNoCase(_T("M")) == 0)// Minute
		return 60.0;
	else if (format.CmpNoCase(_T("S")) == 0)// Second (Do nothing)
		return 1.0;
	else if (format.CmpNoCase(_T("X")) == 0)// Millisecond
		return 0.001;

	// TODO:  Generate a warning to tell the user we didn't understand their format

	return 0.0;
}

//=============================================================================
// Class:			DataFile
// Function:		DescriptionsMatch
//
// Description:		Determines if the list of descriptions in this file match
//					the descriptions given in the specified file.
//
// Input Arguments:
//		file	= const DataFile&
//
// Output Arguments:
//		None
//
// Return Value:
//		bool
//
//=============================================================================
bool DataFile::DescriptionsMatch(const DataFile &file) const
{
	return DescriptionsMatch(file.mDescriptions);
}

//=============================================================================
// Class:			DataFile
// Function:		DescriptionsMatch
//
// Description:		Determines if the list of descriptions in this file match
//					the descriptions given in the specified file.
//
// Input Arguments:
//		descriptions	= const wxArrayString&
//
// Output Arguments:
//		None
//
// Return Value:
//		bool
//
//=============================================================================
bool DataFile::DescriptionsMatch(const wxArrayString &descriptions) const
{
	if (mDescriptions.Count() != descriptions.Count())
		return false;

	unsigned int i;
	for (i = 0; i < descriptions.Count(); ++i)
	{
		if (mDescriptions[i].compare(descriptions[i]) != 0)
			return false;
	}

	return true;
}

}// namespace LibPlot2D
