#include <stdio.h>

#ifdef _WIN32
    #include <conio.h>
#else
    #include <termios.h>
    #include <unistd.h>
#endif // _WIN32

enum keys {
    KEY_ERROR = -1,
    KEY_ENTER = 256,
    KEY_UP,                   // перекрестись
    KEY_DOWN,
    KEY_RIGHT,
    KEY_LEFT,
    KEY_ESCAPE,
    KEY_OTHER
};

int readKey(void) {
    #ifdef _WIN32
    int key = _getch();

    if (key == 0 || key == 224) {
        switch(_getch()) {
            case 72: return KEY_UP;
            case 80: return KEY_DOWN;
            case 77: return KEY_RIGHT;
            case 75: return KEY_LEFT;
            default: return KEY_OTHER;
        }
    }

    if (key == '\r')
        return KEY_ENTER;
    if (key == '\033')
        return KEY_ESCAPE;

    return key;
    #else
    struct termios settings, saved;

    if (tcgetattr(STDIN_FILENO, &saved) == -1)
        return KEY_ERROR;

    settings = saved;
    settings.c_lflag &= ~(ICANON | ECHO);
    settings.c_cc[VMIN] = 1;
    settings.c_cc[VTIME] = 0;

    if (tcsetattr(STDIN_FILENO, TCSANOW, &settings) == -1)
        return KEY_ERROR;

    unsigned char ch;
    int key = KEY_ERROR;

    if (read(STDIN_FILENO, &ch, 1) == 1) {
        key = ch;
        if (ch == '\r' || ch == '\n')
            key = KEY_ENTER;
        else if (ch == '\033') {
            key = KEY_ESCAPE;
            settings.c_cc[VMIN] = 0;
            settings.c_cc[VTIME] = 1;

            if (tcsetattr(STDIN_FILENO, TCSANOW, &settings) == -1)
                key = KEY_ERROR;

            else if (read(STDIN_FILENO, &ch, 1) == 1) {
                key = KEY_OTHER;

                if (ch == '[' || ch == 'O') {
                    if (read(STDIN_FILENO, &ch, 1) == 1) {
                        switch (ch) {
                            case 'A': key = KEY_UP; break;
                            case 'B': key = KEY_DOWN; break;
                            case 'C': key = KEY_RIGHT; break;
                            case 'D': key = KEY_LEFT; break;
                        }
                    }
                }
            }
        }
    }
    if (tcsetattr(STDIN_FILENO, TCANOW, &saved) == -1)
        return KEY_ERROR;

    return key;
    #endif // _WIN32
}
