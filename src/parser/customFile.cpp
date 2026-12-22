/*=============================================================================
                                   LibPlot2D
                       Copyright Kerry R. Loux 2011-2016

                  This code is licensed under the GPLv2 License
                    (http://opensource.org/licenses/GPL-2.0).
=============================================================================*/

// File:  customFile.cpp
// Date:  10/4/2012
// Auth:  K. Loux
// Desc:  File class for custom (non-XML) files defined by the user using
//        an XML file.

// Standard C++ headers
#include <algorithm>

// Local headers
#include "lp2d/parser/customFile.h"
#include "lp2d/utilities/dataset2D.h"

namespace LibPlot2D
{

//=============================================================================
// Class:			CustomFile
// Function:		IsType
//
// Description:		Method for determining if the specified file is this
//					type of file.
//
// Input Arguments:
//		fileName	= const wxString&
//
// Output Arguments:
//		None
//
// Return Value:
//		bool, true if this object can process the specified file, false otherwise
//
//=============================================================================
bool CustomFile::IsType(const wxString &fileName)
{
	CustomFileFormat format(fileName);
	return format.IsCustomFormat() && !format.IsXML();
}

//=============================================================================
// Class:			CustomFile
// Function:		CreateDelimiterList
//
// Description:		Overload.  Creates the delimiter list.  If no delimiter
//					is specified in the custom definition, this is the same
//					as DataFile, otherwise we limit the delimiter list to
//					contain only the delimiter specified.
//
// Input Arguments:
//		None
//
// Output Arguments:
//		None
//
// Return Value:
//		wxArrayString
//
//=============================================================================
wxArrayString CustomFile::CreateDelimiterList() const
{
	if (mFileFormat.GetDelimiter().IsEmpty())
		return DataFile::CreateDelimiterList();

	wxArrayString delimiterList;
	delimiterList.Add(mFileFormat.GetDelimiter());
	return delimiterList;
}

//=============================================================================
// Class:			CustomFile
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
unsigned int CustomFile::GetRawDataSize(const unsigned int &selectedCount) const
{
	if (mFileFormat.IsAsynchronous())
		return selectedCount * 2;

	return DataFile::GetRawDataSize(selectedCount);
}

//=============================================================================
// Class:			CustomFile
// Function:		ExtractData
//
// Description:		Parses the file and reads data into vectors.  Only extracts
//					the data the user selected for display.  Handles asynchronous
//					and time-formatted data as special cases.
//
// Input Arguments:
//		file		= std::ifstream& previously opened input stream to read from
//		choices		= const wxArrayInt& indicating the user's choices
//		factors		= std::vector<double>& containing the list of scaling factors
//
// Output Arguments:
//		rawData		= std::vector<std::vector<double>>& containing the data
//		errorString	= wxString&
//
// Return Value:
//		bool, true for success, false otherwise
//
//=============================================================================
bool CustomFile::ExtractData(std::ifstream &file, const wxArrayInt &choices,
	std::vector<std::vector<double>>& rawData, std::vector<double> &factors,
	wxString &errorString) const
{
	if (mFileFormat.IsAsynchronous() || !mFileFormat.GetTimeFormat().IsEmpty())
		return ExtractSpecialData(file, choices, rawData, factors, errorString);

	return DataFile::ExtractData(file, choices, rawData, factors, errorString);
}

//=============================================================================
// Class:			CustomFile
// Function:		AssembleDatasets
//
// Description:		Takes raw data in std::vector<double> format and populates
//					this object's data member with it.  If the format is
//					asynchronous, it handles that as a special case.
//
// Input Arguments:
//		rawData		= const std::vector<std::vector<double>>&
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
void CustomFile::AssembleDatasets(
	const std::vector<std::vector<double>>& rawData)
{
	if (mFileFormat.IsAsynchronous())
		AssembleAsynchronousDatasets(rawData);
	else
		DataFile::AssembleDatasets(rawData);
}

//=============================================================================
// Class:			CustomFile
// Function:		GetCurveInformation
//
// Description:		Parses the file and assembles descriptions for each column
//					based on the contents of the header rows.  Also reports
//					the number of header rows back to the calling function.
//					If custom descriptions and scaling factors are specified,
//					these are used in place of the defaults.
//
// Input Arguments:
//		None
//
// Output Arguments:
//		headerLineCount	= unsigned int& number of lines making up this file's header
//		factors			= std::vector<double>& containing scaling factors
//		nonNumericColumns	= wxArrayInt&
//
// Return Value:
//		wxArrayString containing the descriptions
//
//=============================================================================
wxArrayString CustomFile::GetCurveInformation(unsigned int &headerLineCount,
	std::vector<double> &factors, wxArrayInt &nonNumericColumns) const
{
	wxArrayString names = DataFile::GetCurveInformation(headerLineCount,
		factors, nonNumericColumns);
	mFileFormat.ProcessChannels(names, factors);

	if (!mFileFormat.GetTimeUnits().IsEmpty())
		names[0] = _T("Time [") + mFileFormat.GetTimeUnits() + _T("]");

	return names;
}

//=============================================================================
// Class:			CustomFile
// Function:		ExtractSpecialData
//
// Description:		Parses the file and reads data into vectors.  Only extracts
//					the data the user selected for display.  This handles the
//					special cases of asynchronous and time-formatted data.
//
// Input Arguments:
//		file		= std::ifstream& previously opened input stream to read from
//		choices		= const wxArrayInt& indicating the user's choices
//		factors		= std::vector<double>& containing the list of scaling factors
//
// Output Arguments:
//		rawData		= std::vector<std::vector<double>>& containing the data
//		errorString	= wxString&
//
// Return Value:
//		bool, true for success, false otherwise
//
//=============================================================================
bool CustomFile::ExtractSpecialData(std::ifstream &file,
	const wxArrayInt &choices, std::vector<std::vector<double>>& rawData,
	std::vector<double> &factors, wxString &errorString) const
{
	const std::vector<unsigned int> columns(SelectColumns(choices, factors));
	const unsigned int lastColumn(*std::max_element(columns.begin(), columns.end()));

	std::string nextLine;
	wxArrayString parsed;
	unsigned int lineNumber(mHeaderLines);
	double timeZero(-1.0);

	while (std::getline(file, nextLine))
	{
		++lineNumber;
		parsed = ParseLineIntoColumns(nextLine, mDelimiter);
		if (parsed.IsEmpty())
			continue;

		// Asynchronous data doesn't require a value in every column
		if (parsed.size() < columns.size() || parsed.size() <= mTimeColumn ||
			(!mFileFormat.IsAsynchronous() && parsed.size() <= lastColumn))
		{
			if (!file.eof() &&
				(mFileFormat.GetEndIdentifier().IsEmpty() ||
				parsed[0].Cmp(mFileFormat.GetEndIdentifier()) != 0))
				wxMessageBox(_T("Terminating data extraction prior to reaching end-of-file."),
					_T("Column Count Mismatch"), wxICON_WARNING);
			return true;
		}

		const bool success(mFileFormat.IsAsynchronous() ?
			ExtractAsynchronousData(timeZero, parsed, columns, rawData, errorString) :
			ExtractSynchronousData(timeZero, parsed, columns, rawData, errorString));
		if (!success)
		{
			errorString.Append(wxString::Format(" at line %u", lineNumber));
			return false;
		}
	}

	return true;
}

//=============================================================================
// Class:			CustomFile
// Function:		ExtractAsynchronousData
//
// Description:		Extracts data from asynchronous data line.
//
// Input Arguments:
//		timeZero	= double&
//		parsedLine	= const wxArrayString&
//		columns		= const std::vector<unsigned int>&, time column, followed by others
//
// Output Arguments:
//		rawData		= std::vector<std::vector<double>>& containing the data
//		errorString	= wxString&
//
// Return Value:
//		bool, true for success, false otherwise
//
//=============================================================================
bool CustomFile::ExtractAsynchronousData(double &timeZero,
	const wxArrayString &parsedLine, const std::vector<unsigned int>& columns,
	std::vector<std::vector<double>>& rawData, wxString& errorString) const
{
	double time;
	if (!ExtractTime(timeZero, parsedLine[columns[0]], time, errorString))
		return false;

	for (std::vector<unsigned int>::size_type i = 1; i < columns.size(); ++i)
	{
		double value;
		if (columns[i] >= parsedLine.size() || !StripQuotes(parsedLine[columns[i]]).ToDouble(&value))
			continue;// No value for this channel at this time

		rawData[(i - 1) * 2].push_back(time);
		rawData[(i - 1) * 2 + 1].push_back(value);
	}

	return true;
}

//=============================================================================
// Class:			CustomFile
// Function:		ExtractSynchronousData
//
// Description:		Extracts data from synchronous data line.
//
// Input Arguments:
//		timeZero	= double&
//		parsedLine	= const wxArrayString&
//		columns		= const std::vector<unsigned int>&, time column, followed by others
//
// Output Arguments:
//		rawData		= std::vector<std::vector<double>>& containing the data
//		errorString	= wxString&
//
// Return Value:
//		bool, true for success, false otherwise
//
//=============================================================================
bool CustomFile::ExtractSynchronousData(double &timeZero,
	const wxArrayString &parsedLine, const std::vector<unsigned int>& columns,
	std::vector<std::vector<double>>& rawData, wxString &errorString) const
{
	double value;
	if (!ExtractTime(timeZero, parsedLine[columns[0]], value, errorString))
		return false;
	rawData[0].push_back(value);

	for (std::vector<unsigned int>::size_type i = 1; i < columns.size(); ++i)
	{
		if (!StripQuotes(parsedLine[columns[i]]).ToDouble(&value))
		{
			errorString = _T("Failed to convert string to number");
			return false;
		}
		rawData[i].push_back(value);
	}

	return true;
}

//=============================================================================
// Class:			CustomFile
// Function:		ExtractTime
//
// Description:		Converts text to time.  If there is a special format, the time
//					is relative to the first time in the file.
//
// Input Arguments:
//		timeZero	= double&, negative if this is the first time
//		text		= const wxString&
//
// Output Arguments:
//		timeZero	= double&
//		time		= double&
//		errorString	= wxString&
//
// Return Value:
//		bool, true for success, false otherwise
//
//=============================================================================
bool CustomFile::ExtractTime(double& timeZero, const wxString& text,
	double& time, wxString& errorString) const
{
	if (mFileFormat.GetTimeFormat().IsEmpty())
	{
		if (!StripQuotes(text).ToDouble(&time))
		{
			errorString = _T("Failed to convert string to number");
			return false;
		}
		return true;
	}

	time = GetTimeValue(text, mFileFormat.GetTimeFormat(), mFileFormat.GetTimeUnits());
	if (timeZero < 0.0)
		timeZero = time;
	time -= timeZero;

	return true;
}

//=============================================================================
// Class:			CustomFile
// Function:		AssembleAsynchronousDatasets
//
// Description:		Takes raw data in std::vector<double> format and populates
//					this object's data member with it.  This handles the special
//					case of asynchronous data.
//
// Input Arguments:
//		rawData		= const std::vector<std::vector<double>>&
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
void CustomFile::AssembleAsynchronousDatasets(
	const std::vector<std::vector<double>>& rawData)
{
	assert(rawData.size() % 2 == 0);

	unsigned int i;
	for (i = 0; i < rawData.size(); i += 2)
	{
		std::unique_ptr<Dataset2D> dataset(std::make_unique<Dataset2D>(rawData[i].size()));
		std::copy(rawData[i].begin(), rawData[i].end(), dataset->GetX().begin());
		std::copy(rawData[i + 1].begin(), rawData[i + 1].end(), dataset->GetY().begin());
		dataset->MultiplyXData(mScales[0]);
		*dataset *= mScales[i / 2 + 1];// First scale is for the time column
		mData.push_back(std::move(dataset));
	}
}

//=============================================================================
// Class:			CustomFile
// Function:		DoTypeSpecificLoadTasks
//
// Description:		Sets non-standard flags for this class.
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
void CustomFile::DoTypeSpecificLoadTasks()
{
	mIgnoreConsecutiveDelimiters = !mFileFormat.IsAsynchronous();
	mTimeColumn = mFileFormat.GetTimeColumn();
	mTimeFormat = mFileFormat.GetTimeFormat();
	mHeaderLines = mFileFormat.GetStartRow();
}

}// namespace LibPlot2D
