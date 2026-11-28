/*
 This file is part of TrenchBroom.

 TrenchBroom is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 TrenchBroom is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with TrenchBroom. If not, see <http://www.gnu.org/licenses/>.
 */

#pragma once

#include <QListWidget>

#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace tb::ui
{

/**
 * The folder pane of a browser: "All" followed by one row per folder (entity group or
 * material collection). Picking a row emits the folder's key, or nullopt for "All".
 */
class FolderList : public QListWidget
{
  Q_OBJECT
public:
  using Folder = std::pair<QString, std::string>; // label, key

  explicit FolderList(QWidget* parent = nullptr);

  // Keeps the current folder if it is still listed, otherwise falls back to "All".
  void setFolders(const std::vector<Folder>& folders);
  void selectAll();
  std::optional<std::string> currentFolder() const;

signals:
  void folderSelected(const std::optional<std::string>& key);
};

} // namespace tb::ui
