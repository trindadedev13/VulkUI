/* SPDX-License-Identifier: GPL-3.0-only */
/* The keyboard of the system.
 *
 * iOS gives it to a view that edits text, so there is a UITextView behind the
 * one of Vulkan, where nobody sees it. It takes care of suggestions, corrections
 * and accents, and the program gets the whole text and the cursor. */
#import <UIKit/UIKit.h>

#include <stdlib.h>
#include <string.h>

#include "ios.h"

@interface VulkUIKeyboard : NSObject <UITextViewDelegate>
@end

static VulkUIKeyboard *keyboard;

static size_t bytes(NSString *s)
{
        return [s lengthOfBytesUsingEncoding:NSUTF8StringEncoding];
}

@implementation VulkUIKeyboard {
        VulkUIIOS *_state;
        UITextView *_text;
        /* what the program already knows */
        NSString *_last;
        NSUInteger _last_cursor;
        /* what it asked for */
        uint32_t _revision;
        size_t _max;
        bool _lines;
        bool _setting; /* it is not the user who changes it */
}

- (instancetype)initWithState:(VulkUIIOS *)state behind:(UIView *)view
{
        self = [super init];
        _state = state;
        _last = @"";
        _text = [[UITextView alloc] initWithFrame:CGRectMake(0, 0, 200, 40)];
        _text.delegate = self;
        _text.scrollsToTop = NO;
        _text.accessibilityElementsHidden = YES;
        [view.superview insertSubview:_text belowSubview:view];
        [NSNotificationCenter.defaultCenter
                addObserver:self
                   selector:@selector(moved:)
                       name:UIKeyboardWillChangeFrameNotification
                     object:nil];
        return self;
}

/* ---- from the program ---- */

- (void)setInput:(VulkUIInput)input lines:(bool)lines
{
        bool code = input != VULKUI_INPUT_TEXT;

        _lines = lines;
        _text.autocapitalizationType =
                input == VULKUI_INPUT_SOURCE ?
                        UITextAutocapitalizationTypeNone :
                code ? UITextAutocapitalizationTypeAllCharacters :
                       UITextAutocapitalizationTypeSentences;
        _text.autocorrectionType = code ? UITextAutocorrectionTypeNo :
                                          UITextAutocorrectionTypeDefault;
        _text.spellCheckingType = code ? UITextSpellCheckingTypeNo :
                                         UITextSpellCheckingTypeDefault;
        _text.smartQuotesType = code ? UITextSmartQuotesTypeNo :
                                       UITextSmartQuotesTypeDefault;
        _text.smartDashesType = code ? UITextSmartDashesTypeNo :
                                       UITextSmartDashesTypeDefault;
        _text.returnKeyType = lines ? UIReturnKeyDefault : UIReturnKeyDone;
        [_text reloadInputViews]; /* if it was open for another field */
}

- (void)setText:(NSString *)text cursor:(NSUInteger)cursor
{
        _setting = true;
        [_text unmarkText];
        if (![_text.text isEqualToString:text])
                _text.text = text;
        _text.selectedRange = NSMakeRange(MIN(cursor, text.length), 0);
        _setting = false;
        _last = [text copy];
        _last_cursor = MIN(cursor, text.length);
}

- (void)update
{
        NSString *text, *before;
        VulkUIInput input;
        bool wanted, lines;

        lock(&_state->lock);
        wanted = _state->want_keyboard;
        text = [NSString stringWithUTF8String:_state->want_text];
        before = [[NSString alloc] initWithBytes:_state->want_text
                                          length:_state->want_cursor
                                        encoding:NSUTF8StringEncoding];
        input = _state->want_input;
        lines = _state->want_lines;
        _max = _state->want_max;
        _revision = _state->want_revision;
        unlock(&_state->lock);

        if (!wanted) {
                [_text resignFirstResponder];
                return;
        }
        [self setInput:input lines:lines];
        [self setText:text ? text : @"" cursor:before.length];
        [_text becomeFirstResponder];
}

/* ---- to the program ---- */

/* If it asked for another text, what is here is old. */
- (void)tell:(NSString *)text cursor:(NSUInteger)cursor close:(bool)close
{
        char *typed = text ? strdup(text.UTF8String) : NULL;

        lock(&_state->lock);
        if (_state->want_keyboard && _state->want_revision == _revision) {
                if (typed) {
                        free(_state->typed);
                        _state->typed = typed;
                        _state->typed_cursor =
                                bytes([text substringToIndex:cursor]);
                        typed = NULL;
                }
                _state->keyboard_closed |= close;
                condition_tell(&_state->changed);
        }
        unlock(&_state->lock);
        free(typed);
}

- (void)look
{
        NSString *text = _text.text;
        NSUInteger cursor = NSMaxRange(_text.selectedRange);

        if (_setting)
                return;
        /* not in the middle of a character that takes more than one key */
        if (!_text.markedTextRange && bytes(text) > _max) {
                while (bytes(text) > _max)
                        text = [text substringToIndex:
                                [text rangeOfComposedCharacterSequenceAtIndex:
                                        text.length - 1].location];
                [self setText:text cursor:cursor];
                cursor = _last_cursor;
        } else if ([text isEqualToString:_last] && cursor == _last_cursor) {
                return;
        }
        _last = [text copy];
        _last_cursor = MIN(cursor, text.length);
        [self tell:_last cursor:_last_cursor close:false];
}

- (void)textViewDidChange:(UITextView *)view
{
        [self look];
}

- (void)textViewDidChangeSelection:(UITextView *)view
{
        [self look];
}

- (BOOL)textView:(UITextView *)view
        shouldChangeTextInRange:(NSRange)range
                replacementText:(NSString *)text
{
        NSCharacterSet *breaks = NSCharacterSet.newlineCharacterSet;

        if (!_lines && [text isEqualToString:@"\n"]) { /* the key of the end */
                [self tell:nil cursor:0 close:true];
                return NO;
        }
        if (!_lines && [text rangeOfCharacterFromSet:breaks].length > 0) {
                [view insertText:[[text componentsSeparatedByCharactersInSet:
                                                breaks]
                                         componentsJoinedByString:@" "]];
                return NO; /* it was pasted */
        }
        /* what does not fit is refused, instead of losing the end */
        return text.length == 0 || view.markedTextRange ||
               bytes(view.text) - bytes([view.text substringWithRange:range]) +
                               bytes(text) <=
                       _max;
}

/* the iPad has a key that closes it */
- (void)textViewDidEndEditing:(UITextView *)view
{
        [self tell:nil cursor:0 close:true];
}

- (void)moved:(NSNotification *)news
{
        CGRect frame = [news.userInfo[UIKeyboardFrameEndUserInfoKey]
                CGRectValue];
        UIView *view = _text.superview;
        CGFloat bottom = CGRectGetMaxY(view.bounds), covered;

        if (!view.window)
                return;
        frame = [view convertRect:frame
                fromCoordinateSpace:view.window.screen.coordinateSpace];
        covered = bottom - CGRectGetMinY(frame);
        /* closed, or the small one of the iPad, that floats */
        if (covered < 0 || CGRectGetMaxY(frame) < bottom - 1)
                covered = 0;
        lock(&_state->lock);
        _state->inset_keyboard = (float)covered * _state->density;
        _state->woken = true;
        condition_tell(&_state->changed);
        unlock(&_state->lock);
}

@end

void vulkui_ios_keyboard_open(VulkUIIOS *s, void *view)
{
        keyboard = [[VulkUIKeyboard alloc] initWithState:s
                                                  behind:(__bridge UIView *)view];
}

void vulkui_ios_keyboard_update(void)
{
        dispatch_async(dispatch_get_main_queue(), ^{
                [keyboard update];
        });
}
