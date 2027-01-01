/*
 * Actual Control -- keyboard, mouse and trackpad sharing between Macs
 * SPDX-FileCopyrightText: (C) 2027 A. Ichou
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control file added: 2027-01-01 by A. Ichou; see NOTICE.md.
 */

#import "ActualControlBridge.h"

#include "base/Log.h"
#include "base/LogOutputters.h"
#include "common/Constants.h"
#include "common/ExitCodes.h"
#include "common/Settings.h"
#include "common/UrlConstants.h"
#include "common/VersionInfo.h"
#include "deskflow/ScreenUnlock.h"
#include "net/CodeProof.h"
#include "net/FingerprintDatabase.h"
#include "net/SecureUtils.h"

#include <algorithm>
#include <filesystem>
#include <map>
#include <memory>

namespace {

std::string text(NSString *string)
{
  return string.UTF8String;
}

NSString *text(const std::string &string)
{
  return [[[NSString alloc] initWithBytes:string.data() length:string.size() encoding:NSUTF8StringEncoding] autorelease]
             ?: @"";
}

std::string bytes(NSData *data)
{
  return {static_cast<const char *>(data.bytes), data.length};
}

NSData *data(const std::string &bytes)
{
  return [NSData dataWithBytes:bytes.data() length:bytes.size()];
}

Fingerprint sha256(NSData *digest)
{
  return {Fingerprint::Type::Sha256, bytes(digest)};
}

//! Hands the messages of the C++ code to the app
class MessageOutputter : public ILogOutputter
{
public:
  using Handler = void (^)(ACMessageLevel level, NSString *message);

  explicit MessageOutputter(Handler handler) : m_handler([handler copy])
  {
  }
  ~MessageOutputter() override
  {
    [m_handler release];
  }

  bool write(LogLevel::Level level, const std::string &line) override
  {
    using enum LogLevel::Level;
    const auto messageLevel = level <= Error     ? ACMessageLevelError
                              : level == Warning ? ACMessageLevelWarning
                              : level == Info    ? ACMessageLevelInfo
                                                 : ACMessageLevelDebug;
    // the app adds the time and the level itself
    const auto start = LogLevel::toOption(level) + ": ";
    const auto position = line.find(start);
    @autoreleasepool {
      m_handler(messageLevel, text(position == std::string::npos ? line : line.substr(position + start.size())));
    }
    return false; // and not to the console too
  }

private:
  Handler m_handler;
};

} // namespace

@implementation ACAppInfo

+ (NSString *)name
{
  return @(kAppName);
}

+ (NSString *)identifier
{
  return @(kAppId);
}

+ (NSString *)summary
{
  return @(kAppDescription);
}

+ (NSString *)copyright
{
  return @(kCopyright);
}

+ (NSString *)shortVersion
{
  return @(kVersion);
}

+ (NSString *)displayVersion
{
  return @(kDisplayVersion);
}

+ (NSString *)exactVersion
{
  return [NSString stringWithFormat:@"%s+%s", kVersion, kVersionGitSha];
}

+ (NSString *)helpAddress
{
  return @(kUrlHelp);
}

+ (NSString *)coreName
{
  return @(kCoreBinName);
}

+ (NSString *)coreSocketName
{
  return @(kCoreIpcName);
}

+ (NSString *)keychainService
{
  return @(deskflow::screenunlock::kKeychainService);
}

+ (NSInteger)exitArguments
{
  return s_exitArgs;
}

+ (NSInteger)exitDuplicate
{
  return s_exitDuplicate;
}

@end

@implementation ACSettingsFile

+ (void)setMessageHandler:(void (^)(ACMessageLevel, NSString *))handler
{
  static auto *log = new Log; // never destroyed: threads use it
  log->setFilter(LogLevel::Level::Debug);
  log->insert(new MessageOutputter(handler));
}

+ (NSString *)stringForKey:(NSString *)key
{
  return text(Settings::value(text(key)).toString());
}

+ (BOOL)boolForKey:(NSString *)key
{
  return Settings::value(text(key)).toBool();
}

+ (NSInteger)integerForKey:(NSString *)key
{
  return Settings::value(text(key)).toInt();
}

+ (double)doubleForKey:(NSString *)key
{
  return Settings::value(text(key)).toDouble();
}

+ (void)setString:(NSString *)value forKey:(NSString *)key
{
  Settings::setValue(text(key), text(value));
}

+ (void)setBool:(BOOL)value forKey:(NSString *)key
{
  Settings::setValue(text(key), bool(value));
}

+ (void)setInteger:(NSInteger)value forKey:(NSString *)key
{
  Settings::setValue(text(key), int(value));
}

+ (void)setDouble:(double)value forKey:(NSString *)key
{
  Settings::setValue(text(key), value);
}

+ (BOOL)isKnownKey:(NSString *)key
{
  return std::ranges::find(Settings::validKeys(), text(key)) != Settings::validKeys().end();
}

+ (void)replaceGroup:(NSString *)group values:(NSDictionary<NSString *, id> *)values
{
  std::map<std::string, Settings::Value> entries;
  for (NSString *key in values) {
    const id value = values[key];
    entries[text(key)] = [value isKindOfClass:NSNumber.class] ? Settings::Value([value intValue])
                                                              : Settings::Value(text((NSString *)value));
  }
  Settings::replaceGroup(text(group), entries);
}

+ (NSString *)folder
{
  return text(Settings::settingsPath());
}

+ (NSString *)serverConfigFile
{
  return text(Settings::serverConfigFile());
}

+ (NSString *)ownServerConfigFile
{
  return text(Settings::defaultValue(Settings::Server::ExternalConfigFile).toString());
}

+ (NSString *)trustedServersFile
{
  return text(Settings::tlsTrustedServersDb());
}

+ (NSString *)trustedClientsFile
{
  return text(Settings::tlsTrustedClientsDb());
}

+ (void)clear
{
  Settings::clear();
  const std::filesystem::path folder = Settings::settingsPath();
  std::error_code ignored;
  std::filesystem::remove_all(folder, ignored);
  // an empty folder: without one the next start takes over Orbit's settings again
  std::filesystem::create_directories(folder, ignored);
}

@end

@implementation ACCertificateFile

+ (BOOL)createAtPath:(NSString *)path bits:(NSInteger)bits name:(NSString *)name error:(NSError **)error
{
  if (![NSFileManager.defaultManager createDirectoryAtPath:path.stringByDeletingLastPathComponent
                               withIntermediateDirectories:YES
                                                attributes:nil
                                                     error:error])
    return NO;
  try {
    deskflow::generatePemSelfSignedCert(text(path), int(bits), text(name));
  } catch (const std::exception &e) {
    if (error != nullptr)
      *error = [NSError errorWithDomain:@(kAppId) code:1 userInfo:@{NSLocalizedDescriptionKey : @(e.what())}];
    return NO;
  }
  return YES;
}

@end

@implementation ACTrustedComputers

+ (BOOL)file:(NSString *)path contains:(NSData *)fingerprint
{
  FingerprintDatabase trusted;
  trusted.read(text(path));
  return trusted.isTrusted(sha256(fingerprint));
}

+ (BOOL)file:(NSString *)path add:(NSData *)fingerprint
{
  FingerprintDatabase trusted;
  trusted.read(text(path));
  trusted.addTrusted(sha256(fingerprint));
  return trusted.write(text(path));
}

@end

@implementation ACCodeProof {
  std::unique_ptr<CodeProof> _proof;
}

- (nullable instancetype)initWithCode:(NSString *)code
                             isAsking:(BOOL)isAsking
                               asking:(NSData *)asking
                                asked:(NSData *)asked
{
  self = [super init];
  if (self != nil) {
    try {
      _proof = std::make_unique<CodeProof>(
          isAsking ? CodeProof::Side::Asking : CodeProof::Side::Asked, text(code), bytes(asking), bytes(asked)
      );
    } catch (const std::exception &) {
      return nil;
    }
  }
  return self;
}

- (NSData *)share
{
  return data(_proof->share());
}

- (NSData *)proof
{
  return data(_proof->proof());
}

- (BOOL)takeOtherShare:(NSData *)share
{
  try {
    return _proof->setOtherShare(bytes(share));
  } catch (const std::exception &) {
    return NO;
  }
}

- (BOOL)accepts:(NSData *)proof
{
  return _proof->accepts(bytes(proof));
}

@end
