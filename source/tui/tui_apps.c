/**
 * @file tui_apps.c
 * @author Ben Marples
 * @brief
 */

//------------------------------------------------------------------------------
// Includes
#include "tui_apps.h"
#include "framebuffer.h"
#include "kstring.h"
#include "io.h"
#include "kmem.h"

//------------------------------------------------------------------------------
// Function Declarations
ERR_t TUI_CMD_bg(const int argc, char *argv[]);
ERR_t TUI_CMD_fg(const int argc, char *argv[]);
ERR_t TUI_CMD_clear(const int argc, char *argv[]);

//------------------------------------------------------------------------------
// Function Implementations

Process process_arr[1];

typedef struct
{
    const char *opt_str;
    void (*opt_cb)(const FB_COLOUR c);
    FB_COLOUR opt_value;
} TUI_CMD_bg_otps_t;

static TUI_CMD_bg_otps_t TUI_CMD_bg_opts[] = {
    {.opt_str = "black", .opt_cb = FB_set_BG_ALL, .opt_value = BLACK},
    {.opt_str = "blue", .opt_cb = FB_set_BG_ALL, .opt_value = BLUE},
    {.opt_str = "green", .opt_cb = FB_set_BG_ALL, .opt_value = GREEN},
    {.opt_str = "cyan", .opt_cb = FB_set_BG_ALL, .opt_value = CYAN},
    {.opt_str = "red", .opt_cb = FB_set_BG_ALL, .opt_value = RED},
    {.opt_str = "magenta", .opt_cb = FB_set_BG_ALL, .opt_value = MAGENTA},
    {.opt_str = "brown", .opt_cb = FB_set_BG_ALL, .opt_value = BROWN},
    {.opt_str = "light-grey", .opt_cb = FB_set_BG_ALL, .opt_value = LIGHT_GREY},
    {.opt_str = "dark-grey", .opt_cb = FB_set_BG_ALL, .opt_value = DARK_GREY},
    {.opt_str = "light-blue", .opt_cb = FB_set_BG_ALL, .opt_value = LIGHT_BLUE},
    {.opt_str = "light-green", .opt_cb = FB_set_BG_ALL, .opt_value = LIGHT_GREEN},
    {.opt_str = "light-cyan", .opt_cb = FB_set_BG_ALL, .opt_value = LIGHT_CYAN},
    {.opt_str = "light-red", .opt_cb = FB_set_BG_ALL, .opt_value = LIGHT_RED},
    {.opt_str = "light-magenta", .opt_cb = FB_set_BG_ALL, .opt_value = LIGHT_MAGENTA},
    {.opt_str = "light-brown", .opt_cb = FB_set_BG_ALL, .opt_value = LIGHT_BROWN},
    {.opt_str = "white", .opt_cb = FB_set_BG_ALL, .opt_value = WHITE},
};

static TUI_CMD_bg_otps_t TUI_CMD_fg_opts[] = {
    {.opt_str = "black", .opt_cb = FB_set_FG_ALL, .opt_value = BLACK},
    {.opt_str = "blue", .opt_cb = FB_set_FG_ALL, .opt_value = BLUE},
    {.opt_str = "green", .opt_cb = FB_set_FG_ALL, .opt_value = GREEN},
    {.opt_str = "cyan", .opt_cb = FB_set_FG_ALL, .opt_value = CYAN},
    {.opt_str = "red", .opt_cb = FB_set_FG_ALL, .opt_value = RED},
    {.opt_str = "magenta", .opt_cb = FB_set_FG_ALL, .opt_value = MAGENTA},
    {.opt_str = "brown", .opt_cb = FB_set_FG_ALL, .opt_value = BROWN},
    {.opt_str = "light-grey", .opt_cb = FB_set_FG_ALL, .opt_value = LIGHT_GREY},
    {.opt_str = "dark-grey", .opt_cb = FB_set_FG_ALL, .opt_value = DARK_GREY},
    {.opt_str = "light-blue", .opt_cb = FB_set_FG_ALL, .opt_value = LIGHT_BLUE},
    {.opt_str = "light-green", .opt_cb = FB_set_FG_ALL, .opt_value = LIGHT_GREEN},
    {.opt_str = "light-cyan", .opt_cb = FB_set_FG_ALL, .opt_value = LIGHT_CYAN},
    {.opt_str = "light-red", .opt_cb = FB_set_FG_ALL, .opt_value = LIGHT_RED},
    {.opt_str = "light-magenta", .opt_cb = FB_set_FG_ALL, .opt_value = LIGHT_MAGENTA},
    {.opt_str = "light-brown", .opt_cb = FB_set_FG_ALL, .opt_value = LIGHT_BROWN},
    {.opt_str = "white", .opt_cb = FB_set_FG_ALL, .opt_value = WHITE},
};

ERR_t TUI_CMD_bg(const int argc, char *argv[])
{
    static const char *usage_msg = "Usage of bg is bg -color-; use bg -h to get all possible colors";
    if (argc != 2)
    {
        FB_set_cursor_newline();
        FB_write_string(usage_msg, strlen(usage_msg));
        FB_set_cursor_newline();
        return ERR_GENERIC;
    }

    int cap = sizeof(TUI_CMD_bg_opts) / sizeof(TUI_CMD_bg_opts[0]);

    for (int i = 0; i < cap; i++)
    {
        if ((strcmp(argv[1], TUI_CMD_bg_opts[i].opt_str)) == 0)
        {
            TUI_CMD_bg_opts[i].opt_cb(TUI_CMD_bg_opts[i].opt_value);
            FB_set_cursor_newline();
            return ERR_NONE;
        }
    }

    if ((strcmp(argv[1], "-h")) == 0)
    {
        FB_set_cursor_newline();
        FB_write_string("Color Options: ", strlen("Color Options: "));
        FB_set_cursor_newline();
        for (int color = 0; color < cap; color++)
        {
            FB_write_string(TUI_CMD_bg_opts[color].opt_str, strlen(TUI_CMD_bg_opts[color].opt_str));
            FB_set_BG_CELL_INDEX(TUI_CMD_bg_opts[color].opt_value, FB_get_cursor());
            FB_set_cursor_newline();
        }
        return ERR_NONE;
    }

    FB_set_cursor_newline();
    FB_write_string(usage_msg, strlen(usage_msg));
    FB_set_cursor_newline();
    return ERR_GENERIC;
}

ERR_t TUI_CMD_fg(const int argc, char *argv[])
{
    static const char *usage_msg = "Usage of fg is fg -color-; use fg -h to get all possible colors";
    if (argc != 2)
    {
        FB_set_cursor_newline();
        FB_write_string(usage_msg, strlen(usage_msg));
        FB_set_cursor_newline();
        return ERR_GENERIC;
    }

    int cap = sizeof(TUI_CMD_fg_opts) / sizeof(TUI_CMD_fg_opts[0]);

    for (int i = 0; i < cap; i++)
    {
        if ((strcmp(argv[1], TUI_CMD_fg_opts[i].opt_str)) == 0)
        {
            TUI_CMD_fg_opts[i].opt_cb(TUI_CMD_fg_opts[i].opt_value);
            FB_set_cursor_newline();
            return ERR_NONE;
        }
    }

    if ((strcmp(argv[1], "-h")) == 0)
    {
        FB_set_cursor_newline();
        FB_write_string("Color Options: ", strlen("Color Options: "));
        FB_set_cursor_newline();
        for (int color = 0; color < cap; color++)
        {
            FB_write_string(TUI_CMD_fg_opts[color].opt_str, strlen(TUI_CMD_fg_opts[color].opt_str));
            FB_set_CHAR_CELL_INDEX('A', FB_get_cursor());
            FB_set_FG_CELL_INDEX(TUI_CMD_bg_opts[color].opt_value, FB_get_cursor());
            FB_set_cursor_newline();
        }
        return ERR_NONE;
    }

    FB_set_cursor_newline();
    FB_write_string(usage_msg, strlen(usage_msg));
    FB_set_cursor_newline();
    return ERR_GENERIC;
}

ERR_t TUI_CMD_clear(__attribute__((unused)) const int argc, __attribute__((unused)) char *argv[])
{
    FB_move_cursor(0);
    FB_set_CHAR_ALL(' ');
    FB_set_BG_ALL(BLACK);
    FB_set_FG_ALL(WHITE);
    return ERR_NONE;
}

ERR_t TUI_CMD_help(__attribute__((unused)) const int argc, __attribute__((unused)) char *argv[])
{
    int cmd_count = sizeof(TUI_app_table) / sizeof(TUI_app_table[0]);

    if (argc == 1)
    {
        for (int i = 0; i < cmd_count; i++)
        {
            FB_set_cursor_newline();
            FB_write_string(TUI_app_table[i].usage, strlen(TUI_app_table[i].usage));
        }
        FB_set_cursor_newline();
        return ERR_NONE;
    }
    if (argc == 2)
    {
        for (int i = 0; i < cmd_count; i++)
        {
            if (!strcmp(argv[1], TUI_app_table[i].cmd))
            {
                FB_set_cursor_newline();
                FB_write_string(TUI_app_table[i].usage, strlen(TUI_app_table[i].usage));
                FB_set_cursor_newline();
                return ERR_NONE;
            }
        }
        FB_set_cursor_newline();
        FB_write_string("help: command unknown", strlen("help: command unknown"));
        FB_set_cursor_newline();
        return ERR_NONE;
    }

    FB_set_cursor_newline();
    FB_write_string(TUI_app_table[TUI_HELP].usage, strlen(TUI_app_table[TUI_HELP].usage));
    FB_set_cursor_newline();
    return ERR_GENERIC;
}

ERR_t TUI_CMD_shutdown(__attribute__((unused)) const int argc, __attribute__((unused)) char *argv[])
{
    shutdown();
    return ERR_NONE;
}

ERR_t TUI_CMD_Proc(const int argc, char *argv[])
{
    if (argc != 2 || strcmp(argv[1], "-h") == 0)
    {
        FB_set_cursor_newline();
        FB_write_string(TUI_app_table[TUI_RUN].usage, strlen(TUI_app_table[TUI_RUN].usage));
        FB_set_cursor_newline();
        return ERR_GENERIC;
    }

    if (argc == 2)
    {
        // Cache screen To be returned after process runs
        // FrameBuffer cache[FB_MAX_COL * FB_MAX_ROW];
        // memcpy(&cache,(FrameBuffer*)FRAME_BUFFER_START,FB_MAX_COL * FB_MAX_ROW);

        process_arr[0].process_enter(process_arr[0].proc);
        
        
        // memcpy((FrameBuffer*)FRAME_BUFFER_START,&cache,FB_MAX_COL * FB_MAX_ROW);


    }

    return ERR_NONE;
}