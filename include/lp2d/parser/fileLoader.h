/*=============================================================================
                                   LibPlot2D
                       Copyright Kerry R. Loux 2011-2016

                  This code is licensed under the GPLv2 License
                    (http://opensource.org/licenses/GPL-2.0).
=============================================================================*/

// File:  fileLoader.h
// Date:  12/22/2026
// Auth:  K. Loux
// Desc:  Reads curves from files and writes curves to files.

#ifndef FILE_LOADER_H_
#define FILE_LOADER_H_

// Local headers
#include "lp2d/parser/dataFile.h"
#include "lp2d/parser/fileTypeManager.h"
#include "lp2d/utilities/dataset2D.h"

// wxWidgets headers
#include <wx/arrstr.h>
#include <wx/string.h>

// Standard C++ headers
#include <functional>
#include <memory>
#include <type_traits>
#include <vector>

namespace LibPlot2D
{

class PlotModel;

/// Reads and writes files containing curves.  Remembers which files were
/// loaded and what was selected from them, so they can be loaded again.
class FileLoader
{
public:
	/// Function that chooses which columns to load (by asking the user, for
	/// example).  The selection initially contains the choices made for the
	/// previous file if it had the same columns.  Loading is cancelled if the
	/// function leaves the list of selections empty.
	typedef std::function<void(DataFile& file, DataFile::SelectionData& selection)> SelectionFunction;

	/// Constructor.
	///
	/// \param selectColumns Function that chooses which columns to load.
	explicit FileLoader(SelectionFunction selectColumns);

	/// Adds a descendant of DataFile to the list of recognizable file types.
	template<typename T>
	void RegisterFileType();

	/// Registers all file types that are included with LibPlot2D.
	void RegisterAllBuiltInFileTypes();

	/// Contents of one or more files.
	struct Contents
	{
		struct Curve
		{
			std::unique_ptr<Dataset2D> data;
			wxString name;
		};

		std::vector<Curve> curves;
		wxString xLabel;
		bool removeExisting = true;///< True to replace existing curves.
	};

	/// Loads files.
	///
	/// \param fileList       Names of the files.
	/// \param plotIsEmpty    Indicates if there are no existing curves.  If so,
	///                       files with only one curve are loaded without
	///                       choosing columns.
	/// \param contents [out] Contents of the files.
	///
	/// \returns True if at least one file was loaded.
	bool Load(const wxArrayString& fileList, const bool& plotIsEmpty, Contents& contents);

	/// Gets the names of the files that were loaded most recently.
	/// \returns List of file names.
	const wxArrayString& GetLastFiles() const { return mLastFiles; }

	/// Writes text to a new temporary file in the current directory.
	///
	/// \param text           Text to write.
	/// \param fileName [out] Name of the file.
	///
	/// \returns True if the file was written.
	static bool WriteTemporaryFile(const wxString& text, wxString& fileName);

	/// Writes all curves to a text file.  Columns are separated by tabs if the
	/// file extension is .txt, otherwise they are separated by commas.
	///
	/// \param fileName Name of the file.  Existing files are replaced.
	/// \param model    Curves to write.
	/// \param xLabel   Description of the X data.
	///
	/// \returns False if the file could not be opened.
	static bool Export(const wxString& fileName, const PlotModel& model, const wxString& xLabel);

private:
	SelectionFunction mSelectColumns;
	FileTypeManager mFileTypeManager;

	wxArrayString mLastFiles;
	DataFile::SelectionData mLastSelection;
	wxArrayString mLastDescriptions;

	static wxString GenerateTemporaryFileName(const unsigned int& length = 10);
};

template<typename T>
void FileLoader::RegisterFileType()
{
	static_assert(std::is_base_of<DataFile, T>::value,
		"T must be a descendant of DataFile");
	mFileTypeManager.RegisterFileType(T::IsType, DataFile::Create<T>);
}

}// namespace LibPlot2D

#endif// FILE_LOADER_H_
