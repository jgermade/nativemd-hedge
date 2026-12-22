/*
 * main.m - Sonic 2 as a macOS app: no arguments, no terminal. The first time it asks for the
 * player's ROM, checks that it is the one the C was made from (REV01, SHA-256) and keeps a copy
 * in ~/Library/Application Support/Sonic 2 nativemd, where the options, the savestates and the
 * log go too (nmd_play_main puts them next to the ROM). Then it starts itself again, so that
 * SDL finds an NSApplication of its own making. Arguments, if any, are s2-play's (--mod...).
 */
#import <Cocoa/Cocoa.h>
#import <CommonCrypto/CommonDigest.h>
#include <mach-o/dyld.h>
#include <unistd.h>

#include "sonic2.h"

static NSString *const rev01 = @"193bc4064ce0daf27ea9e908ed246d87ec576cc294833badebb590b6ad8e8f6b";

static bool is_rev01(NSData *rom)
{
    unsigned char d[CC_SHA256_DIGEST_LENGTH];
    if (!rom) return false;
    CC_SHA256(rom.bytes, (CC_LONG)rom.length, d);
    NSMutableString *s = [NSMutableString string];
    for (size_t i = 0; i < sizeof d; i++) [s appendFormat:@"%02x", d[i]];
    return [s isEqualToString:rev01];
}

static void say(NSString *title, NSString *text)
{
    NSAlert *a = [[NSAlert alloc] init];
    a.messageText = title;
    a.informativeText = text;
    [a runModal];
}

/* Ask until it is the right one, kept at path; false if the player gives up */
static bool ask_rom(NSString *path)
{
    [NSApplication sharedApplication];
    [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
    [NSApp activateIgnoringOtherApps:YES];
    for (;;) {
        NSOpenPanel *p = [NSOpenPanel openPanel];
        p.message = @"Choose your Sonic the Hedgehog 2 ROM (revision 01, .bin or .md)";
        p.prompt = @"Play";
        if ([p runModal] != NSModalResponseOK) return false;
        NSData *rom = [NSData dataWithContentsOfURL:p.URL];
        NSError *e = nil;
        if (!is_rev01(rom))
            say(@"This is not the ROM the game needs",
                @"It has to be Sonic the Hedgehog 2 (World), revision 01, unmodified: 1,048,576 bytes.");
        else if ([rom writeToFile:path options:NSDataWritingAtomic error:&e]) return true;
        else { say(@"The ROM could not be kept", e.localizedDescription); return false; }
    }
}

int main(int argc, char **argv)
{
    char rom[1024], self[1024];
    @autoreleasepool {
        const char *home = getenv("S2_APP_HOME");       /* the checks': not the player's folder */
        NSString *dir = home ? @(home) :
            [NSSearchPathForDirectoriesInDomains(NSApplicationSupportDirectory, NSUserDomainMask, YES).firstObject
                stringByAppendingPathComponent:@"Sonic 2 nativemd"];
        NSString *path = [dir stringByAppendingPathComponent:@"sonic2.bin"];
        [[NSFileManager defaultManager] createDirectoryAtPath:dir withIntermediateDirectories:YES attributes:nil error:nil];
        if (!is_rev01([NSData dataWithContentsOfFile:path])) {
            if (!ask_rom(path)) return 0;
            uint32_t n = sizeof self;
            if (_NSGetExecutablePath(self, &n) == 0) execv(self, argv);
        }
        if (![path getFileSystemRepresentation:rom maxLength:sizeof rom]) return 2;
        if (!isatty(2)) freopen([dir stringByAppendingPathComponent:@"log.txt"].fileSystemRepresentation, "w", stderr);
    }
    char **args = calloc((size_t)argc + 3, sizeof *args);
    if (!args) return 2;
    int n = 0;
    args[n++] = argv[0];
    args[n++] = rom;
    args[n++] = (char *)"--native";
    for (int i = 1; i < argc; i++) args[n++] = argv[i];
    int rc = s2_play(n, args);
    free(args);
    return rc;
}
