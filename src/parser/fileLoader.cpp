/*=============================================================================
                                   LibPlot2D
                       Copyright Kerry R. Loux 2011-2016

                  This code is licensed under the GPLv2 License
                    (http://opensource.org/licenses/GPL-2.0).
=============================================================================*/

// File:  fileLoader.cpp
// Date:  12/22/2026
// Auth:  K. Loux
// Desc:  Reads curves from files and writes curves to files.

// Local headers
#include "lp2d/parser/fileLoader.h"
#include "lp2d/model/plotModel.h"
#include "lp2d/parser/baumullerFile.h"
#include "lp2d/parser/customFile.h"
#include "lp2d/parser/customXMLFile.h"
#include "lp2d/parser/genericFile.h"
#include "lp2d/parser/kollmorgenFile.h"
#include "lp2d/utilities/arrayStringCompare.h"
#include "lp2d/utilities/guiUtilities.h"

// wxWidgets headers
#include <wx/wx.h>
#include <wx/file.h>

// Standard C++ headers
#include <fstream>
#include <map>

namespace LibPlot2D
{

//=============================================================================
// Class:			FileLoader
// Function:		FileLoader
//
// Description:		Constructor for FileLoader class.
//
// Input Arguments:
//		selectColumns	= SelectionFunction
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
FileLoader::FileLoader(SelectionFunction selectColumns)
	: mSelectColumns(std::move(selectColumns))
{
}

//=============================================================================
// Class:			FileLoader
// Function:		RegisterAllBuiltInFileTypes
//
// Description:		Registers all file types that are included with LibPlot2D.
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
void FileLoader::RegisterAllBuiltInFileTypes()
{
	RegisterFileType<BaumullerFile>();
	RegisterFileType<KollmorgenFile>();
	RegisterFileType<CustomFile>();
	RegisterFileType<CustomXMLFile>();
	RegisterFileType<GenericFile>();
}

//=============================================================================
// Class:			FileLoader
// Function:		Load
//
// Description:		Loads files.  Files with the same columns use the same selections.
//
// Input Arguments:
//		fileList	= const wxArrayString&
//		plotIsEmpty	= const bool&
//		contents	= Contents&, set to the contents of the files
//
// Output Arguments:
//		None
//
// Return Value:
//		bool, true if at least one file was loaded
//
//=============================================================================
bool FileLoader::Load(const wxArrayString& fileList, const bool& plotIsEmpty, Contents& contents)
{
	std::map<wxArrayString, DataFile::SelectionData, ArrayStringCompare> selections;
	DataFile::SelectionData selection;
	std::vector<std::unique_ptr<DataFile>> loaded;
	contents = Contents();

	for (const auto& fileName : fileList)
	{
		std::unique_ptr<DataFile> file(mFileTypeManager.GetDataFile(fileName));
		if (!file)
			continue;// TODO:  Error message?

		file->Initialize();

		const auto existing(selections.find(file->GetAllDescriptions()));
		if (existing != selections.end())
			selection = existing->second;
		else
		{
			if (plotIsEmpty && file->GetAllDescriptions().Count() == 2)// 2 descriptions because X column counts as one
			{
				// No existing data (no need for "Remove Existing Curves?") and
				// only one curve in file - no need to choose anything
				selection.selections.Clear();
				selection.selections.Add(0);
			}
			else
			{
				if (file->DescriptionsMatch(mLastDescriptions))
					selection = mLastSelection;
				else
					selection.selections.Clear();

				mSelectColumns(*file, selection);
				if (selection.selections.IsEmpty())
					return false;
			}
			selections[file->GetAllDescriptions()] = selection;
		}

		if (!file->Load(selection))
			continue;

		for (unsigned int i = 0; i < file->GetDataCount(); ++i)
		{
			wxString name(file->GetDescription(i + 1));
			if (fileList.Count() > 1)
				name.Append(_T(" : ") + GuiUtilities::ExtractFileNameFromPath(fileName));
			contents.curves.push_back(Contents::Curve{ std::move(file->GetDataset(i)), name });
		}

		loaded.push_back(std::move(file));
	}

	if (loaded.empty())
		return false;

	contents.xLabel = loaded.front()->GetDescription(0);
	contents.removeExisting = selection.removeExisting;

	mLastFiles = fileList;
	mLastSelection = selection;
	mLastDescriptions = loaded.back()->GetAllDescriptions();

	return true;
}

//=============================================================================
// Class:			FileLoader
// Function:		WriteTemporaryFile
//
// Description:		Writes text to a new temporary file.
//
// Input Arguments:
//		text		= const wxString&
//		fileName	= wxString&, set to the name of the file
//
// Output Arguments:
//		None
//
// Return Value:
//		bool, true if successful
//
//=============================================================================
bool FileLoader::WriteTemporaryFile(const wxString& text, wxString& fileName)
{
	do
	{
		fileName = GenerateTemporaryFileName();
	} while (wxFile::Exists(fileName));

	std::ofstream file(fileName.mb_str(), std::ios::out);
	if (!file.is_open() || !file.good())
		return false;

	file << text;
	return true;
}

//=============================================================================
// Class:			FileLoader
// Function:		GenerateTemporaryFileName
//
// Description:		Generates a random file name.
//
// Input Arguments:
//		length	= const unsigned int&
//
// Output Arguments:
//		None
//
// Return Value:
//		wxString
//
//=============================================================================
wxString FileLoader::GenerateTemporaryFileName(const unsigned int& length)
{
	wxString name;
	unsigned int i;
	for (i = 0; i < length; ++i)
		name.Append((char)((rand() % 52) + 65));

	// Remove illegal characters
#ifdef __WXMSW__
	name.Replace(_T("?"), _T(""));
	name.Replace(_T("\""), _T(""));
	name.Replace(_T("\\"), _T(""));
	name.Replace(_T("/"), _T(""));
	name.Replace(_T(":"), _T(""));
	name.Replace(_T("*"), _T(""));
	name.Replace(_T("|"), _T(""));
	name.Replace(_T("<"), _T(""));
	name.Replace(_T(">"), _T(""));
#else
	name.Replace(_T("/"), _T(""));
#endif

	name.Append(_T(".tmp"));

	return name;
}

//=============================================================================
// Class:			FileLoader
// Function:		Export
//
// Description:		Writes all curves to a text file.
//
// Input Arguments:
//		fileName	= const wxString&
//		model		= const PlotModel&
//		xLabel		= const wxString&
//
// Output Arguments:
//		None
//
// Return Value:
//		bool, true if successful
//
//=============================================================================
bool FileLoader::Export(const wxString& fileName, const PlotModel& model, const wxString& xLabel)
{
	if (model.GetCurveCount() == 0)
		return true;

	wxString delimiter;
	if (fileName.Mid(fileName.Last('.')).CmpNoCase(_T(".txt")) == 0)
		delimiter = _T("\t");
	else
		delimiter = _T(",");// FIXME:  Need to handle descriptions containing commas so we don't have problems with import later on

	// Export both x and y data in case of asynchronous data or FFT, etc.
	std::ofstream outFile(fileName.mb_str(), std::ios::out);
	if (!outFile.is_open() || !outFile.good())
		return false;

	unsigned int i, j(0);
	wxString temp;
	for (i = 0; i < model.GetCurveCount(); ++i)
	{
		if (model.GetName(i).Contains(_T("FFT")) || model.GetName(i).Contains(_T("FRF")))
			outFile << "Frequency [Hz]" << delimiter;
		else
		{
			if (delimiter.Cmp(",") == 0)
			{
				temp = xLabel;
				temp.Replace(",", ";");
				outFile << temp.utf8_str().data() << delimiter;
			}
			else
				outFile << xLabel.utf8_str().data() << delimiter;
		}

		if (delimiter.Cmp(",") == 0)
		{
			temp = model.GetName(i);
			temp.Replace(",", ";");
			outFile << temp.utf8_str().data();
		}
		else
			outFile << model.GetName(i).utf8_str().data();

		if (i == model.GetCurveCount() - 1)
			outFile << '\n';
		else
			outFile << delimiter;
	}

	outFile.precision(14);

	bool done(false);
	while (!done)
	{
		done = true;
		for (i = 0; i < model.GetCurveCount(); ++i)
		{
			if (j < model.GetData(i).GetNumberOfPoints())
				outFile << model.GetData(i).GetX()[j] << delimiter << model.GetData(i).GetY()[j];
			else
				outFile << delimiter;

			if (i == model.GetCurveCount() - 1)
				outFile << '\n';
			else
				outFile << delimiter;

			if (j + 1 < model.GetData(i).GetNumberOfPoints())
				done = false;
		}

		++j;
	}

	outFile.close();
	return true;
}

}// namespace LibPlot2D
