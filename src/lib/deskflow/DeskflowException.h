/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025 - 2026 Deskflow Developers
 * SPDX-FileCopyrightText: (C) 2012 - 2016 Synergy App Ltd
 * SPDX-FileCopyrightText: (C) 2002 Chris Schoeneman
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control modifications: 2027-01-01 by A. Ichou; see NOTICE.md.
 */

#pragma once

#include "base/BaseException.h"

/**
 * @brief The DeskflowException class Generic deskflow exception class
 */
class DeskflowException : public BaseException
{
  using BaseException::BaseException;
};

/**
 * @brief BadClientException - Thrown when the client fails to follow the protocol.
 */
class BadClientException : public DeskflowException
{
  using DeskflowException::DeskflowException;

protected:
  std::string getWhat() const throw() override;
};

/**
 * @brief InvalidProtocolException - Thrown when the server protocol is unreconized.
 */
class InvalidProtocolException : public DeskflowException
{
  using DeskflowException::DeskflowException;

protected:
  std::string getWhat() const throw() override;
};

//! Incompatible client exception
/*!
Thrown when a client attempting to connect has an incompatible version.
*/
class IncompatibleClientException : public DeskflowException
{
public:
  IncompatibleClientException(int major, int minor);

  //! @name accessors
  //@{

  //! Get client's major version number
  int getMajor() const noexcept;
  //! Get client's minor version number
  int getMinor() const noexcept;

  //@}

protected:
  std::string getWhat() const throw() override;

private:
  int m_major;
  int m_minor;
};

//! Generic exit eception
/*!
Thrown when we want to abort, with the opportunity to clean up. This is a
little bit of a hack, but it's a better way of exiting, than just calling
exit(int).
*/
class ExitAppException : public DeskflowException
{
public:
  explicit ExitAppException(int code);
  ~ExitAppException() throw() override = default;

  //! Get the exit code
  int getCode() const noexcept;

protected:
  std::string getWhat() const throw() override;

private:
  int m_code;
};
