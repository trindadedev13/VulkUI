/* SPDX-License-Identifier: GPL-3.0-only */
/* The finger and the keyboard of iOS: what drive.sh does in the other systems,
 * but only a test of Xcode can touch another program. INPUT_LOG is where
 * input_test, that is already running, says what it asks for. */
#import <XCTest/XCTest.h>

#define WAIT 60 /* seconds without news, in a busy simulator */

@interface Input : XCTestCase
@end

@implementation Input {
        XCUIApplication *_app;
        bool _explained;
}

- (XCUICoordinate *)at:(NSArray<NSString *> *)words from:(NSUInteger)i
{
        XCUICoordinate *corner =
                [_app coordinateWithNormalizedOffset:CGVectorMake(0, 0)];

        return [corner coordinateWithOffset:CGVectorMake(words[i].doubleValue,
                                                         words[i + 1]
                                                                 .doubleValue)];
}

/* The key with that name, in the letters or in the numbers. -typeText: does not
 * see the view that types, and a person does not use it either. */
- (void)press:(NSString *)name
{
        XCUIElement *keyboard = _app.keyboards.firstMatch;
        NSPredicate *same = [NSPredicate
                predicateWithFormat:@"label ==[c] %@ OR identifier ==[c] %@",
                                    name, name];

        XCTAssertTrue([keyboard waitForExistenceWithTimeout:10],
                      @"there is no keyboard: %@", _app.debugDescription);
        /* the first time, iOS explains the keyboard over it */
        if (!_explained) {
                XCUIElement *next = _app.buttons[@"Continue"];

                if ([next waitForExistenceWithTimeout:3])
                        [next tap];
                _explained = true;
        }
        for (int i = 0; i < 2; ++i) {
                XCUIElement *key =
                        [keyboard.keys matchingPredicate:same].firstMatch;

                if (!key.exists)
                        key = [keyboard.buttons matchingPredicate:same]
                                      .firstMatch;
                if (key.exists) {
                        [key tap];
                        return;
                }
                [keyboard.keys[@"more"] tap];
        }
        XCTFail(@"there is no key %@: %@", name, _app.debugDescription);
}

- (void)act:(NSString *)line
{
        NSArray<NSString *> *words = [line componentsSeparatedByString:@" "];
        NSString *what = words[1];

        if ([what isEqualToString:@"tap"])
                [[self at:words from:3] tap];
        else if ([what isEqualToString:@"drag"] ||
                 [what isEqualToString:@"move"])
                [[self at:words from:3]
                          pressForDuration:0.05
                        thenDragToCoordinate:[self at:words from:5]];
        else if ([what isEqualToString:@"type"])
                for (NSUInteger i = 8; i < line.length; ++i) {
                        NSString *c =
                                [line substringWithRange:NSMakeRange(i, 1)];

                        [self press:[c isEqualToString:@" "] ? @"space" : c];
                }
        else if ([words[2] isEqualToString:@"backspace"])
                [self press:@"delete"];
        else if ([words[2] isEqualToString:@"done"])
                [self press:@"done"];
        else
                XCTFail(@"it can not %@", line);
}

- (NSUInteger)touchesIn:(NSString *)path
{
        NSString *log = [NSString stringWithContentsOfFile:path
                                                  encoding:NSUTF8StringEncoding
                                                     error:nil];

        return [log componentsSeparatedByString:@"   released at"].count - 1;
}

/* Leaves the program and comes back, and it has to go on. The place it touches
 * has nothing that input_test asks for. iOS may keep the first touch, while it
 * still opens the program: a person would touch again, and that has to work. */
- (void)leaveAndTouch:(NSString *)path
{
        XCUICoordinate *nothing =
                [_app coordinateWithNormalizedOffset:CGVectorMake(0.5, 0.7)];

        for (int i = 0; i < 5; ++i) {
                NSUInteger before = [self touchesIn:path];
                int lost = -1;

                [XCUIDevice.sharedDevice pressButton:XCUIDeviceButtonHome];
                /* also before it ends leaving */
                [NSThread sleepForTimeInterval:i * 0.4];
                [_app activate];
                while ([self touchesIn:path] == before) {
                        NSDate *since = [NSDate date];

                        XCTAssertLessThan(++lost, 4,
                                          @"no touch after coming back %d times",
                                          i + 1);
                        [nothing tap];
                        while (-since.timeIntervalSinceNow < 10 &&
                               [self touchesIn:path] == before)
                                [NSThread sleepForTimeInterval:0.2];
                }
                if (lost > 0)
                        NSLog(@"lost %d touches after coming back", lost);
        }
}

- (void)testInput
{
        NSString *path = NSProcessInfo.processInfo.environment[@"INPUT_LOG"];
        NSUInteger done = 0;
        NSDate *last;

        self.continueAfterFailure = NO;
        _app = [[XCUIApplication alloc]
                initWithBundleIdentifier:@"dev.trindade.vulkui.input"];
        [_app activate]; /* this alone can take a minute */
        [self leaveAndTouch:path];
        last = [NSDate date];
        while (-last.timeIntervalSinceNow < WAIT) {
                NSString *log =
                        [NSString stringWithContentsOfFile:path
                                                  encoding:NSUTF8StringEncoding
                                                     error:nil];
                NSUInteger i = 0;

                for (NSString *line in [log componentsSeparatedByString:@"\n"]) {
                        if ([line isEqualToString:@"end"])
                                return;
                        XCTAssertFalse([line hasPrefix:@"FAIL"], @"%@", line);
                        if (![line hasPrefix:@"do "] || i++ < done)
                                continue;
                        NSLog(@"%@", line);
                        [self act:line];
                        ++done;
                        last = [NSDate date];
                }
                [NSThread sleepForTimeInterval:0.2];
        }
        XCTFail(@"nothing came after %lu actions", (unsigned long)done);
}

@end
