#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <termios.h>
#include <unistd.h>

#define MAX_LINES 1000
#define MAX_LEN   1024

struct termios orig_term;
char *lines[MAX_LINES];
int num_lines = 0;
int cx = 0, cy = 0;
int mode = 0; // 0 = NORMAL, 1 = INSERT, 2 = COMMAND
char cmd[100];
int cmdlen = 0;
char *filename = NULL;

void disableRaw() { tcsetattr(STDIN_FILENO, TCSAFLUSH, &orig_term); }
void enableRaw() {
    tcgetattr(STDIN_FILENO, &orig_term);
    atexit(disableRaw);
    struct termios raw = orig_term;
    raw.c_lflag &= ~(ECHO | ICANON);
    tcsetattr(STDIN_FILENO, TCSAFLUSH, &raw);
}

void loadFile(char *fname) {
    filename = fname;
    FILE *f = fopen(fname, "r");
    if (!f) return;
    char buf[MAX_LEN];
    while (fgets(buf, sizeof(buf), f)) {
        buf[strcspn(buf, "\n")] = 0;
        lines[num_lines++] = strdup(buf);
    }
    fclose(f);
}

void saveFile() {
    if (!filename) return;
    FILE *f = fopen(filename, "w");
    for (int i = 0; i < num_lines; i++)
        fprintf(f, "%s\n", lines[i]);
    fclose(f);
}

void drawScreen() {
    printf("\x1b[2J\x1b[H"); // clear
    for (int i = 0; i < num_lines; i++) {
        if (i == cy)
            printf("%s\n", lines[i]);
        else
            printf("%s\n", lines[i]);
    }
    if (mode == 0) printf("-- NORMAL --\n");
    if (mode == 1) printf("-- INSERT --\n");
    if (mode == 2) printf(":%s\n", cmd);
    fflush(stdout);
}

int main(int argc, char *argv[]) {
    enableRaw();
    if (argc > 1) loadFile(argv[1]);
    if (num_lines == 0) lines[num_lines++] = strdup("");

    drawScreen();

    while (1) {
        char c;
        if (read(STDIN_FILENO, &c, 1) != 1) continue;

        if (mode == 0) { // NORMAL
            if (c == 'i') mode = 1;
            else if (c == ':') { mode = 2; cmdlen = 0; cmd[0] = '\0'; }
            else if (c == 'h' && cx > 0) cx--;
            else if (c == 'l' && cx < (int)strlen(lines[cy])) cx++;
            else if (c == 'j' && cy < num_lines-1) cy++;
            else if (c == 'k' && cy > 0) cy--;
        }
        else if (mode == 1) { // INSERT
            if (c == 27) mode = 0; // ESC
            else if (c == 127) { // backspace
                if (cx > 0) {
                    memmove(&lines[cy][cx-1], &lines[cy][cx], strlen(lines[cy])-cx+1);
                    cx--;
                }
            } else if (c == '\n') {
                char *rest = strdup(&lines[cy][cx]);
                lines[cy][cx] = '\0';
                for (int i = num_lines; i > cy+1; i--)
                    lines[i] = lines[i-1];
                lines[cy+1] = rest;
                num_lines++;
                cy++; cx = 0;
            } else {
                int len = strlen(lines[cy]);
                lines[cy] = realloc(lines[cy], len+2);
                memmove(&lines[cy][cx+1], &lines[cy][cx], len-cx+1);
                lines[cy][cx++] = c;
            }
        }
        else if (mode == 2) { // COMMAND
            if (c == '\n') {
                if (strcmp(cmd, "w") == 0) saveFile();
                else if (strcmp(cmd, "q") == 0) break;
                else if (strcmp(cmd, "wq") == 0) { saveFile(); break; }
                mode = 0;
            } else if (c == 127 && cmdlen > 0) {
                cmd[--cmdlen] = '\0';
            } else if (isprint(c)) {
                cmd[cmdlen++] = c;
                cmd[cmdlen] = '\0';
            } else if (c == 27) mode = 0;
        }

        drawScreen();
    }

    return 0;
}
