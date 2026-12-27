#include "mac_dock.h"

#include <QFileInfo>
#import <Foundation/Foundation.h>

QList<QPair<QString, QString>> macDockApps()
{
    QList<QPair<QString, QString>> out;
    @autoreleasepool {
        NSArray *apps = CFBridgingRelease(
            CFPreferencesCopyAppValue(CFSTR("persistent-apps"), CFSTR("com.apple.dock")));
        if (![apps isKindOfClass:[NSArray class]])
            return out;
        for (NSDictionary *item in apps) {
            if (![item isKindOfClass:[NSDictionary class]])
                continue;
            NSDictionary *tile = item[@"tile-data"];
            if (![tile isKindOfClass:[NSDictionary class]])
                continue;
            NSString *label = tile[@"file-label"];
            NSDictionary *file = tile[@"file-data"];
            NSString *url = [file isKindOfClass:[NSDictionary class]] ? file[@"_CFURLString"] : nil;
            if (![label isKindOfClass:[NSString class]] || ![url isKindOfClass:[NSString class]])
                continue;
            NSString *path = [url hasPrefix:@"file:"] ? [NSURL URLWithString:url].path : url;
            const QString p = QString::fromNSString(path ?: @"");
            if (!p.isEmpty() && QFileInfo::exists(p))
                out.append({QString::fromNSString(label), p});
        }
    }
    return out;
}
