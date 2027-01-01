/*
 * Actual Control -- keyboard, mouse and trackpad sharing between Macs
 * SPDX-FileCopyrightText: (C) 2027 A. Ichou
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control file added: 2027-01-01 by A. Ichou; see NOTICE.md.
 */

#import <Foundation/Foundation.h>

// What the app, in Swift, shares with the core, in C++: the settings file, the
// certificate, the trusted computers and the proof of a code.

NS_ASSUME_NONNULL_BEGIN

//! Names and versions, the same as those of the core
NS_SWIFT_NAME(AppInfo)
@interface ACAppInfo : NSObject
@property(class, readonly) NSString *name;
@property(class, readonly) NSString *identifier;
@property(class, readonly) NSString *summary;
@property(class, readonly) NSString *copyright;
//! Not "version": every Objective-C class has one
@property(class, readonly) NSString *shortVersion;
@property(class, readonly) NSString *displayVersion;
//! What the app and the core compare before they work together
@property(class, readonly) NSString *exactVersion;
@property(class, readonly) NSString *helpAddress;
//! The executable of the core, next to the one of the app
@property(class, readonly) NSString *coreName;
//! The socket the core listens on
@property(class, readonly) NSString *coreSocketName;
//! Under this name the password of this Mac is in the Keychain
@property(class, readonly) NSString *keychainService;
@property(class, readonly) NSInteger exitArguments;
@property(class, readonly) NSInteger exitDuplicate;
@end

typedef NS_ENUM(NSInteger, ACMessageLevel) {
  ACMessageLevelDebug,
  ACMessageLevelInfo,
  ACMessageLevelWarning,
  ACMessageLevelError,
} NS_SWIFT_NAME(MessageLevel);

//! The settings file; keys as in common/Settings.h
NS_SWIFT_NAME(SettingsFile)
@interface ACSettingsFile : NSObject
//! Messages of the C++ code go to @p handler, from any thread
+ (void)setMessageHandler:(void (^NS_SWIFT_SENDABLE)(ACMessageLevel level, NSString *message))handler;

+ (NSString *)stringForKey:(NSString *)key;
+ (BOOL)boolForKey:(NSString *)key;
+ (NSInteger)integerForKey:(NSString *)key;
+ (double)doubleForKey:(NSString *)key;
+ (void)setString:(NSString *)value forKey:(NSString *)key;
+ (void)setBool:(BOOL)value forKey:(NSString *)key;
+ (void)setInteger:(NSInteger)value forKey:(NSString *)key;
+ (void)setDouble:(double)value forKey:(NSString *)key;
//! Whether the settings file may have @p key
+ (BOOL)isKnownKey:(NSString *)key NS_SWIFT_NAME(isKnown(_:));

//! Everything under @p group becomes @p values: texts and whole numbers, which
//! have their keys without the group
+ (void)replaceGroup:(NSString *)group
              values:(NSDictionary<NSString *, id> *)values NS_SWIFT_NAME(replaceGroup(_:with:));

//! The folder with the settings file and everything that belongs to it
@property(class, readonly) NSString *folder;
//! The configuration file the server reads
@property(class, readonly) NSString *serverConfigFile;
//! The one the app writes; another one when the user has one of their own
@property(class, readonly) NSString *ownServerConfigFile;
@property(class, readonly) NSString *trustedServersFile;
@property(class, readonly) NSString *trustedClientsFile;

//! Forgets everything, with the certificate and the trusted computers
+ (void)clear;
@end

//! The certificate this Mac shows to others
NS_SWIFT_NAME(CertificateFile)
@interface ACCertificateFile : NSObject
//! Makes one with its key at @p path; others see @p name when asked to trust it
+ (BOOL)createAtPath:(NSString *)path bits:(NSInteger)bits name:(NSString *)name error:(NSError **)error;
@end

//! A file with the computers the user trusts, by the SHA-256 of their certificate
NS_SWIFT_NAME(TrustedComputers)
@interface ACTrustedComputers : NSObject
+ (BOOL)file:(NSString *)path contains:(NSData *)fingerprint NS_SWIFT_NAME(file(_:contains:));
+ (BOOL)file:(NSString *)path add:(NSData *)fingerprint NS_SWIFT_NAME(file(_:add:));
@end

//! See net/CodeProof.h
NS_SWIFT_NAME(CodeProof)
@interface ACCodeProof : NSObject
- (instancetype)init NS_UNAVAILABLE;
//! @p isAsking: this Mac is the one that asks
- (nullable instancetype)initWithCode:(NSString *)code
                             isAsking:(BOOL)isAsking
                               asking:(NSData *)asking
                                asked:(NSData *)asked;
@property(readonly) NSData *share;
@property(readonly) NSData *proof;
- (BOOL)takeOtherShare:(NSData *)share NS_SWIFT_NAME(takeOtherShare(_:));
- (BOOL)accepts:(NSData *)proof NS_SWIFT_NAME(accepts(_:));
@end

NS_ASSUME_NONNULL_END
