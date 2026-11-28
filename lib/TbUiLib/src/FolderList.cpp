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

#include "ui/FolderList.h"

#include <QSignalBlocker>

namespace tb::ui
{

FolderList::FolderList(QWidget* parent)
  : QListWidget{parent}
{
  setMinimumWidth(60);
  addItem(tr("All"));
  setCurrentRow(0);
  connect(this, &QListWidget::currentRowChanged, this, [&](const int row) {
    if (row >= 0)
    {
      emit folderSelected(currentFolder());
    }
  });
}

void FolderList::setFolders(const std::vector<Folder>& folders)
{
  auto unchanged = static_cast<size_t>(count()) == folders.size() + 1;
  for (int i = 0; unchanged && i < static_cast<int>(folders.size()); ++i)
  {
    const auto* rowItem = item(i + 1);
    unchanged = rowItem->text() == folders[size_t(i)].first
                && rowItem->data(Qt::UserRole).toString().toStdString()
                     == folders[size_t(i)].second;
  }
  if (unchanged)
  {
    return; // browsers reload on every document change
  }

  const auto previous = currentFolder();
  {
    const auto blocker = QSignalBlocker{this};
    while (count() > 1)
    {
      delete takeItem(1);
    }

    auto currentIndex = 0;
    for (size_t i = 0; i < folders.size(); ++i)
    {
      const auto& [label, key] = folders[i];
      auto* folderItem = new QListWidgetItem{label, this};
      folderItem->setData(Qt::UserRole, QString::fromStdString(key));
      if (previous == key)
      {
        currentIndex = static_cast<int>(i) + 1;
      }
    }
    setCurrentRow(currentIndex);
  }

  if (currentFolder() != previous)
  {
    emit folderSelected(currentFolder());
  }
}

void FolderList::selectAll()
{
  setCurrentRow(0);
}

std::optional<std::string> FolderList::currentFolder() const
{
  const auto row = currentRow();
  if (row <= 0)
  {
    return std::nullopt;
  }
  return item(row)->data(Qt::UserRole).toString().toStdString();
}

} // namespace tb::ui
