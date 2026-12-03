#include <SDL.h>
#include <SDL_syswm.h>

#import <UIKit/UIKit.h>

extern "C" int krkr_embed_sdl_view(void *host) {
    if (!host) {
        return -1;
    }
    SDL_Window *window = SDL_GetKeyboardFocus();
    if (!window) {
        window = SDL_GetMouseFocus();
    }
    if (!window) {
        return -1;
    }
    SDL_SysWMinfo info;
    SDL_VERSION(&info.version);
    if (!SDL_GetWindowWMInfo(window, &info) || info.subsystem != SDL_SYSWM_UIKIT) {
        return -1;
    }
    UIWindow *sdl_window = info.info.uikit.window;
    UIView *sdl_view = sdl_window.rootViewController.view;
    UIView *host_view = (__bridge UIView *)host;
    if (!sdl_view || !host_view) {
        return -1;
    }
    if (sdl_view.superview != host_view) {
        sdl_view.frame = host_view.bounds;
        sdl_view.autoresizingMask = UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight;
        [host_view insertSubview:sdl_view atIndex:0];
    } else {
        sdl_view.frame = host_view.bounds;
    }
    sdl_window.hidden = YES;
    [host_view.window makeKeyAndVisible];
    return 0;
}
