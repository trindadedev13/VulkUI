/* SPDX-License-Identifier: GPL-3.0-only */
/* The keyboard of the system.
 *
 * iOS gives it to a view that edits text, so there is a UITextView out of the
 * screen, where nobody sees it. It takes care of suggestions, corrections
 * and accents, and the program gets the whole text and the cursor. There is one
 * for all the windows, that belongs to the last one that asked for it. */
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
@public
        VulkUIIOS *_owner; /* or NULL */
        CGFloat _top; /* in the parent */
@private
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

- (instancetype)initIn:(UIView *)parent
{
        self = [super init];
        _top = CGFLOAT_MAX;
        _last = @"";
        /* Behind the one of Vulkan is not enough: iOS marks the word that it will
         * correct over everything. */
        _text = [[UITextView alloc] initWithFrame:CGRectMake(-1000, 0, 200, 40)];
        _text.delegate = self;
        _text.scrollsToTop = NO;
        _text.accessibilityElementsHidden = YES;
        [parent insertSubview:_text atIndex:0];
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
                input == VULKUI_INPUT_SOURCE || input == VULKUI_INPUT_PLAIN ?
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

- (void)update:(VulkUIIOS *)s
{
        NSString *text, *before;
        VulkUIInput input;
        bool wanted, lines;
        size_t max;
        uint32_t revision;

        lock(&vulkui_ios_lock);
        wanted = s->want_keyboard;
        text = [NSString stringWithUTF8String:s->want_text];
        before = [[NSString alloc] initWithBytes:s->want_text
                                          length:s->want_cursor
                                        encoding:NSUTF8StringEncoding];
        input = s->want_input;
        lines = s->want_lines;
        max = s->want_max;
        revision = s->want_revision;
        unlock(&vulkui_ios_lock);

        if (!wanted) {
                if (_owner == s)
                        [self leave];
                return;
        }
        if (_owner && _owner != s)
                [self tellClosed];
        _owner = s;
        _max = max;
        _revision = revision;
        [self setInput:input lines:lines];
        [self setText:text ? text : @"" cursor:before.length];
        [_text becomeFirstResponder];
        vulkui_ios_place_all(); /* it may already be open, for another one */
}

- (void)leave
{
        [self tellClosed];
        _owner = NULL; /* before the text says that it ended */
        [_text resignFirstResponder];
        vulkui_ios_place_all();
}

/* ---- to the program ---- */

/* If it asked for another text, what is here is old. */
- (void)tell:(NSString *)text cursor:(NSUInteger)cursor close:(bool)close
{
        char *typed;

        if (!_owner)
                return;
        typed = text ? strdup(text.UTF8String) : NULL;
        lock(&vulkui_ios_lock);
        if (_owner->want_keyboard && _owner->want_revision == _revision) {
                if (typed) {
                        free(_owner->typed);
                        _owner->typed = typed;
                        _owner->typed_cursor =
                                bytes([text substringToIndex:cursor]);
                        typed = NULL;
                }
                _owner->keyboard_closed |= close;
                condition_tell(&_owner->changed);
        }
        unlock(&vulkui_ios_lock);
        free(typed);
}

- (void)tellClosed
{
        [self tell:nil cursor:0 close:true];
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
                [self tellClosed];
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
        [self tellClosed];
}

- (void)moved:(NSNotification *)news
{
        CGRect frame = [news.userInfo[UIKeyboardFrameEndUserInfoKey]
                CGRectValue];
        UIView *view = _text.superview;
        CGFloat bottom = CGRectGetMaxY(view.bounds);

        if (!view.window)
                return;
        frame = [view convertRect:frame
                fromCoordinateSpace:view.window.screen.coordinateSpace];
        /* closed, or the small one of the iPad, that floats */
        if (CGRectGetMinY(frame) >= bottom || CGRectGetMaxY(frame) < bottom - 1)
                _top = CGFLOAT_MAX;
        else
                _top = CGRectGetMinY(frame);
        vulkui_ios_place_all();
}

@end

void vulkui_ios_keyboard_open(void *parent)
{
        keyboard = [[VulkUIKeyboard alloc] initIn:(__bridge UIView *)parent];
}

void vulkui_ios_keyboard_update(VulkUIIOS *s)
{
        [keyboard update:s];
}

void vulkui_ios_keyboard_leave(void)
{
        [keyboard leave];
}

VulkUIIOS *vulkui_ios_keyboard_owner(void)
{
        return keyboard ? keyboard->_owner : NULL;
}

double vulkui_ios_keyboard_top(void)
{
        return keyboard->_top;
}
