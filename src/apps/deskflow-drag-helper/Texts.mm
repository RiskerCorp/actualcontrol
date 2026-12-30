/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Lucas Magotteaux
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Orbit file added: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
 */

#import "Texts.h"

#include <algorithm>
#include <cmath>

namespace draghelper {

namespace {

// The helper is not a localized bundle, so AppKit and Foundation would show
// their own words in English. Its few strings come from the table below, in
// the first of the user's preferred languages it has; sizes and durations go
// through ICU-backed formatters given that language's locale.
NSDictionary<NSString *, NSDictionary<NSString *, NSString *> *> *stringTable()
{
  // copyOne: name, destination; copyMany: count, destination; progress: done,
  // total; about: a duration
  static NSDictionary *table = @{
    @"en" : @{@"copyOne" : @"Copying “%1$@” to “%2$@”", @"copyMany" : @"Copying %1$@ items to “%2$@”",
              @"progress" : @"%1$@ of %2$@", @"estimating" : @"Estimating time remaining…",
              @"about" : @"About %@", @"stop" : @"Stop"},
    @"fr" : @{@"copyOne" : @"Copie de « %1$@ » dans « %2$@ »", @"copyMany" : @"Copie de %1$@ éléments dans « %2$@ »",
              @"progress" : @"%1$@ sur %2$@", @"estimating" : @"Estimation du temps restant…",
              @"about" : @"Environ %@", @"stop" : @"Arrêter"},
    @"de" : @{@"copyOne" : @"„%1$@“ wird nach „%2$@“ kopiert", @"copyMany" : @"%1$@ Objekte werden nach „%2$@“ kopiert",
              @"progress" : @"%1$@ von %2$@", @"estimating" : @"Verbleibende Zeit wird berechnet …",
              @"about" : @"Etwa %@", @"stop" : @"Stoppen"},
    @"es" : @{@"copyOne" : @"Copiando «%1$@» en «%2$@»", @"copyMany" : @"Copiando %1$@ ítems en «%2$@»",
              @"progress" : @"%1$@ de %2$@", @"estimating" : @"Calculando el tiempo restante…",
              @"about" : @"Aproximadamente %@", @"stop" : @"Detener"},
    @"it" : @{@"copyOne" : @"Copia di “%1$@” in “%2$@”", @"copyMany" : @"Copia di %1$@ elementi in “%2$@”",
              @"progress" : @"%1$@ di %2$@", @"estimating" : @"Stima del tempo rimanente…",
              @"about" : @"Circa %@", @"stop" : @"Interrompi"},
    @"pt" : @{@"copyOne" : @"Copiando “%1$@” para “%2$@”", @"copyMany" : @"Copiando %1$@ itens para “%2$@”",
              @"progress" : @"%1$@ de %2$@", @"estimating" : @"Estimando o tempo restante…",
              @"about" : @"Cerca de %@", @"stop" : @"Parar"},
    @"nl" : @{@"copyOne" : @"‘%1$@’ wordt gekopieerd naar ‘%2$@’", @"copyMany" : @"%1$@ onderdelen worden gekopieerd naar ‘%2$@’",
              @"progress" : @"%1$@ van %2$@", @"estimating" : @"Resterende tijd wordt geschat…",
              @"about" : @"Ongeveer %@", @"stop" : @"Stop"},
    @"sv" : @{@"copyOne" : @"Kopierar ”%1$@” till ”%2$@”", @"copyMany" : @"Kopierar %1$@ objekt till ”%2$@”",
              @"progress" : @"%1$@ av %2$@", @"estimating" : @"Beräknar återstående tid…",
              @"about" : @"Ungefär %@", @"stop" : @"Stoppa"},
    @"da" : @{@"copyOne" : @"Kopierer “%1$@” til “%2$@”", @"copyMany" : @"Kopierer %1$@ emner til “%2$@”",
              @"progress" : @"%1$@ af %2$@", @"estimating" : @"Anslår resterende tid…",
              @"about" : @"Ca. %@", @"stop" : @"Stop"},
    @"nb" : @{@"copyOne" : @"Kopierer «%1$@» til «%2$@»", @"copyMany" : @"Kopierer %1$@ objekter til «%2$@»",
              @"progress" : @"%1$@ av %2$@", @"estimating" : @"Beregner gjenstående tid …",
              @"about" : @"Omtrent %@", @"stop" : @"Stopp"},
    @"fi" : @{@"copyOne" : @"Kopioidaan ”%1$@” kohteeseen ”%2$@”", @"copyMany" : @"Kopioidaan %1$@ kohdetta kohteeseen ”%2$@”",
              @"progress" : @"%1$@ / %2$@", @"estimating" : @"Arvioidaan jäljellä olevaa aikaa…",
              @"about" : @"Noin %@", @"stop" : @"Pysäytä"},
    @"pl" : @{@"copyOne" : @"Kopiowanie „%1$@” do „%2$@”", @"copyMany" : @"Kopiowanie rzeczy (%1$@) do „%2$@”",
              @"progress" : @"%1$@ z %2$@", @"estimating" : @"Szacowanie pozostałego czasu…",
              @"about" : @"Pozostało około %@", @"stop" : @"Zatrzymaj"},
    @"ru" : @{@"copyOne" : @"Копирование «%1$@» в «%2$@»", @"copyMany" : @"Копирование объектов (%1$@) в «%2$@»",
              @"progress" : @"%1$@ из %2$@", @"estimating" : @"Оценка оставшегося времени…",
              @"about" : @"Осталось примерно %@", @"stop" : @"Остановить"},
    @"uk" : @{@"copyOne" : @"Копіювання «%1$@» до «%2$@»", @"copyMany" : @"Копіювання об’єктів (%1$@) до «%2$@»",
              @"progress" : @"%1$@ з %2$@", @"estimating" : @"Оцінка часу, що залишився…",
              @"about" : @"Залишилось приблизно %@", @"stop" : @"Зупинити"},
    @"cs" : @{@"copyOne" : @"Kopírování „%1$@“ do „%2$@“", @"copyMany" : @"Kopírování položek (%1$@) do „%2$@“",
              @"progress" : @"%1$@ z %2$@", @"estimating" : @"Odhadování zbývajícího času…",
              @"about" : @"Zbývá přibližně %@", @"stop" : @"Zastavit"},
    @"tr" : @{@"copyOne" : @"“%1$@”, “%2$@” konumuna kopyalanıyor", @"copyMany" : @"%1$@ öğe “%2$@” konumuna kopyalanıyor",
              @"progress" : @"%1$@ / %2$@", @"estimating" : @"Kalan süre hesaplanıyor…",
              @"about" : @"Yaklaşık %@", @"stop" : @"Durdur"},
    @"ja" : @{@"copyOne" : @"“%1$@”を“%2$@”にコピー中", @"copyMany" : @"%1$@項目を“%2$@”にコピー中",
              @"progress" : @"%1$@/%2$@", @"estimating" : @"残り時間を計算中…",
              @"about" : @"約%@", @"stop" : @"停止"},
    @"ko" : @{@"copyOne" : @"‘%1$@’을(를) ‘%2$@’(으)로 복사 중", @"copyMany" : @"%1$@개 항목을 ‘%2$@’(으)로 복사 중",
              @"progress" : @"%1$@/%2$@", @"estimating" : @"남은 시간 계산 중…",
              @"about" : @"약 %@", @"stop" : @"중단"},
    @"zh-Hans" : @{@"copyOne" : @"正在将“%1$@”拷贝到“%2$@”", @"copyMany" : @"正在将 %1$@ 个项目拷贝到“%2$@”",
                   @"progress" : @"%1$@/%2$@", @"estimating" : @"正在估算剩余时间…",
                   @"about" : @"大约%@", @"stop" : @"停止"},
    @"zh-Hant" : @{@"copyOne" : @"正在將「%1$@」拷貝到「%2$@」", @"copyMany" : @"正在將 %1$@ 個項目拷貝到「%2$@」",
                   @"progress" : @"%1$@/%2$@", @"estimating" : @"正在估計剩餘時間⋯",
                   @"about" : @"大約%@", @"stop" : @"停止"},
  };
  return table;
}

//! The table's language closest to the user's preferred languages
NSString *uiLanguage()
{
  NSString *language =
      [NSBundle preferredLocalizationsFromArray:stringTable().allKeys forPreferences:NSLocale.preferredLanguages]
          .firstObject;
  return language ?: @"en";
}

//! The user's first preferred language with this Mac's region: its words,
//! plurals and number format (currentLocale would carry English, the
//! helper's own language)
NSLocale *uiLocale()
{
  static NSLocale *locale = nil;
  if (locale != nil) {
    return locale;
  }
  NSString *preferred = NSLocale.preferredLanguages.firstObject ?: @"en";
  NSMutableDictionary *parts = [[NSLocale componentsFromLocaleIdentifier:preferred] mutableCopy];
  if (NSString *region = NSLocale.currentLocale.countryCode; region != nil && parts[NSLocaleCountryCode] == nil) {
    parts[NSLocaleCountryCode] = region;
  }
  locale = [NSLocale localeWithLocaleIdentifier:[NSLocale localeIdentifierFromComponents:parts]];
  return locale;
}

} // namespace

NSString *localized(NSString *key)
{
  NSString *text = stringTable()[uiLanguage()][key];
  return text ?: stringTable()[@"en"][key];
}

// decimal units like Finder: no decimals up to KB, one for MB, two above
NSString *formatBytes(uint64_t bytes)
{
  NSUnitInformationStorage *const units[] = {
      NSUnitInformationStorage.bytes, NSUnitInformationStorage.kilobytes, NSUnitInformationStorage.megabytes,
      NSUnitInformationStorage.gigabytes, NSUnitInformationStorage.terabytes
  };
  double value = static_cast<double>(bytes);
  int unit = 0;
  while (value >= 1000 && unit < 4) {
    value /= 1000;
    ++unit;
  }
  NSLocale *locale = uiLocale();
  NSMeasurementFormatter *mf = [[NSMeasurementFormatter alloc] init];
  mf.locale = locale;
  mf.unitOptions = NSMeasurementFormatterUnitOptionsProvidedUnit;
  // "512 bytes", "12.3 MB"
  mf.unitStyle = unit == 0 ? NSFormattingUnitStyleLong : NSFormattingUnitStyleMedium;
  const NSUInteger decimals = unit < 2 ? 0 : (unit == 2 ? 1 : 2);
  mf.numberFormatter.locale = locale;
  mf.numberFormatter.numberStyle = NSNumberFormatterDecimalStyle;
  mf.numberFormatter.minimumFractionDigits = decimals;
  mf.numberFormatter.maximumFractionDigits = decimals;
  return [mf stringFromMeasurement:[[NSMeasurement alloc] initWithDoubleValue:value unit:units[unit]]];
}

NSString *formatCount(uint32_t count)
{
  NSNumberFormatter *nf = [[NSNumberFormatter alloc] init];
  nf.numberStyle = NSNumberFormatterDecimalStyle;
  nf.locale = uiLocale();
  return [nf stringFromNumber:@(count)];
}

NSString *formatRemaining(double seconds)
{
  NSCalendar *calendar = [NSCalendar calendarWithIdentifier:NSCalendarIdentifierGregorian];
  calendar.locale = uiLocale();
  NSDateComponentsFormatter *df = [[NSDateComponentsFormatter alloc] init];
  df.calendar = calendar;
  df.unitsStyle = NSDateComponentsFormatterUnitsStyleFull;
  df.maximumUnitCount = 1;
  double value = 0;
  if (seconds < 60) {
    df.allowedUnits = NSCalendarUnitSecond;
    value = std::max(1.0, std::ceil(seconds));
  } else if (seconds < 3600) {
    df.allowedUnits = NSCalendarUnitMinute;
    value = std::round(seconds / 60) * 60;
  } else {
    df.allowedUnits = NSCalendarUnitHour;
    value = std::round(seconds / 3600) * 3600;
  }
  return [NSString stringWithFormat:localized(@"about"), [df stringFromTimeInterval:value]];
}

} // namespace draghelper
