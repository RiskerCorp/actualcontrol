/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025 - 2026 Chris Rizzitello <sithlord48@gmail.com>
 * SPDX-FileCopyrightText: (C) 2012 - 2016 Synergy App Ltd
 * SPDX-FileCopyrightText: (C) 2008 Volker Lanz <vl@fidra.de>
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Orbit modifications: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
 */

// ServerConfigDialog: the computers and where they are

#include "ServerConfigDialog.h"
#include "ui_ServerConfigDialog.h"

#include "dialogs/ComputerSettingsDialog.h"
#include "gui/widgets/ArrangementView.h"

#include <QCheckBox>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QToolButton>
#include <QVBoxLayout>

void ServerConfigDialog::setupActualControlPage()
{
  // Actual Control shows a single page: the arrangement of the computers and a few
  // options. The tabs, with the controls Actual Control does not offer (hotkeys,
  // switching, network, config file...), stay hidden so their settings keep
  // their current values.
  ui->tabWidget->hide();

  auto *page = new QWidget(this);
  auto *pageLayout = new QVBoxLayout(page);
  pageLayout->setContentsMargins(0, 0, 0, 0);
  pageLayout->setSpacing(6);

  auto *title = new QLabel(tr("Arrange computers"), page);
  QFont titleFont = title->font();
  titleFont.setPointSizeF(titleFont.pointSizeF() * 1.2);
  titleFont.setWeight(QFont::DemiBold);
  title->setFont(titleFont);

  auto *description = new QLabel(
      tr("To rearrange the computers, drag them to the desired position. The cursor goes from one computer to "
         "another across the edges they share. Double-click a computer to change its settings."),
      page
  );
  description->setWordWrap(true);
  QPalette dimmed = description->palette();
  QColor dimText = dimmed.color(QPalette::WindowText);
  dimText.setAlphaF(0.65);
  dimmed.setColor(QPalette::WindowText, dimText);
  description->setPalette(dimmed);

  m_arrangement = new ArrangementView(&m_computerSetupModel, page);
  m_arrangement->setMinimumHeight(260);

  m_btnAddComputer = new QToolButton(page);
  m_btnAddComputer->setIcon(QIcon::fromTheme(QStringLiteral("list-add")));
  m_btnAddComputer->setToolTip(tr("Add a computer"));
  m_btnRemoveComputer = new QToolButton(page);
  m_btnRemoveComputer->setIcon(QIcon::fromTheme(QStringLiteral("list-remove")));
  m_btnRemoveComputer->setToolTip(tr("Remove the selected computer"));
  m_btnRemoveComputer->setEnabled(false);
  auto *buttons = new QHBoxLayout;
  buttons->setSpacing(2);
  buttons->addWidget(m_btnAddComputer);
  buttons->addWidget(m_btnRemoveComputer);
  buttons->addStretch();

  auto *options = new QGroupBox(tr("Options"), page);
  auto *optionsLayout = new QVBoxLayout(options);
  m_cbFileDragDrop = new QCheckBox(tr("Enable drag and drop of files and folders"), options);
  ui->cbEnableClipboard->setText(tr("Enable clipboard sharing (text)"));
  optionsLayout->addWidget(ui->cbTrackpadGestures);
  optionsLayout->addWidget(m_cbFileDragDrop);
  optionsLayout->addWidget(ui->cbEnableClipboard);

  pageLayout->addWidget(title);
  pageLayout->addWidget(description);
  pageLayout->addSpacing(4);
  pageLayout->addWidget(m_arrangement, 1);
  pageLayout->addLayout(buttons);
  pageLayout->addSpacing(8);
  pageLayout->addWidget(options);
  static_cast<QVBoxLayout *>(layout())->insertWidget(0, page, 1);

  connect(m_arrangement, &ArrangementView::editRequested, this, [this](int column, int row) {
    ComputerSettingsDialog dialog(this, &model().computer(column, row), &model().m_computers);
    dialog.exec();
    Q_EMIT model().computersChanged();
  });
  connect(m_arrangement, &ArrangementView::selectionChanged, this, [this] {
    m_btnRemoveComputer->setEnabled(m_arrangement->selectedCell().x() >= 0 && !m_arrangement->isSelectedServer());
  });
  connect(m_btnAddComputer, &QToolButton::clicked, this, &ServerConfigDialog::addComputerNextToServer);
  connect(m_btnRemoveComputer, &QToolButton::clicked, this, &ServerConfigDialog::removeSelectedComputer);
  connect(m_cbFileDragDrop, &QCheckBox::toggled, this, &ServerConfigDialog::toggleFileDragDrop);

  resize(640, 580);
}

void ServerConfigDialog::addComputerNextToServer()
{
  if (model().isFull())
    return;

  Computer newComputer;
  if (ComputerSettingsDialog dialog(this, &newComputer, &model().m_computers); dialog.exec() != QDialog::Accepted)
    return;

  // put it next to the server: right, left, below, above; else anywhere free
  QPoint server{m_columns / 2, m_rows / 2};
  for (int row = 0; row < m_rows; ++row)
    for (int column = 0; column < m_columns; ++column)
      if (model().computer(column, row).isServer())
        server = {column, row};
  const QPoint around[] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
  for (const auto &offset : around) {
    const auto cell = server + offset;
    if (cell.x() >= 0 && cell.y() >= 0 && cell.x() < m_columns && cell.y() < m_rows &&
        model().computer(cell.x(), cell.y()).isNull()) {
      model().computer(cell.x(), cell.y()) = newComputer;
      Q_EMIT model().computersChanged();
      return;
    }
  }
  model().addComputer(newComputer);
}

void ServerConfigDialog::removeSelectedComputer()
{
  const auto cell = m_arrangement->selectedCell();
  if (cell.x() < 0 || m_arrangement->isSelectedServer())
    return;
  model().computer(cell.x(), cell.y()) = Computer();
  m_arrangement->clearSelection();
  Q_EMIT model().computersChanged();
  onComputerRemoved();
}

bool ServerConfigDialog::addClient(const QString &clientName)
{
  return addComputer(clientName, true);
}

void ServerConfigDialog::addClient()
{
  addComputer("", false);
}

void ServerConfigDialog::onComputerRemoved()
{
  ui->lblNewComputer->setEnabled(true);
  setButtonBoxEnabledButtons();
}

bool ServerConfigDialog::addComputer(const QString &clientName, bool doSilent)
{
  bool isAccepted = false;
  Computer newComputer(clientName);

  if (ComputerSettingsDialog dlg(this, &newComputer, &model().m_computers);
      doSilent || dlg.exec() == QDialog::Accepted) {
    model().addComputer(newComputer);
    isAccepted = true;
  }

  ui->lblNewComputer->setEnabled(!model().isFull());
  return isAccepted;
}
