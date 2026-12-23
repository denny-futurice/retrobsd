#include "stdio.h"

#define C89STR_IMPLEMENTATION
#include "c89str.h"

char *LOGO =
    "888                  888\n 888                  888\n 888                  888\n 88888b. "
    ".d8888b  .d88888\n 888  88b88K     d88  888\n 888  888 Y8888b.888  888\n 888 d88P     X88Y88b "
    "888\n 88888P   88888P   Y88888\n";

const char *COLOR_BLOCK_UPPER =
    "\033[40m \033[41m \033[42m \033[43m \033[44m \033[45m \033[46m \033[47m \033[0m";

const char *COLOR_BLOCK_LOWER =
    "\033[100m \033[101m \033[102m \033[103m \033[104m \033[105m \033[106m \033[107m \033[0m";

struct LengthWidth {
    size_t length, width;
};

struct Logo {
    c89str text;
    struct LengthWidth max_size;
    int padding;
    size_t length;
};

struct LengthWidth calculate_size(c89str text)
{
    struct LengthWidth output;
    const char *cursor = text;
    size_t remaining = c89str_len(text);
    size_t line_len;
    output.width = 0;
    output.length = 0;
    while (remaining > 0) {
        if (c89str_findn(cursor, remaining, "\n", 1, &line_len) == C89STR_SUCCESS) {
            output.length++;
            if (line_len > output.width) {
                output.width = line_len;
            }

            cursor += line_len + 1;
            remaining -= line_len + 1;
        } else {
            output.length++;
            if (remaining > output.width) {
                output.width = remaining;
            }
            break;
        }
    }
    return output;
}

struct Logo new_logo(const char *logo_text)
{
    struct Logo output;
    const char *newline;
    output.text = c89str_new(NULL, logo_text);
    output.max_size = calculate_size(output.text);
    output.length = c89str_len(output.text);
    output.padding = 0;
    return output;
}

struct ReportLine {
    c89str type, text;
};

struct ReportLine new_report_line(const char *type, const char *text)
{
    struct ReportLine output;
    output.type = c89str_new(NULL, type);
    output.text = c89str_new(NULL, text);
    return output;
}

struct ReportLine get_release()
{
    return new_report_line("OS", "2.11 BSD / m68k");
}

struct ReportLine get_cpu()
{
    struct ReportLine output;
    return new_report_line("CPU", "68030");
}

struct ReportLine get_shell()
{
    struct ReportLine output;
    char *shell;

    shell = getenv("SHELL");
    if (shell == NULL) {
        shell = "unknown";
    }
    return new_report_line("Shell", shell);
}

struct ReportLine get_colors(const char *block)
{
    return new_report_line("Color", block);
}

c89str add_spaces(c89str logo_line, int padding)
{
    while (padding >= 1) {
        logo_line = c89str_cat(logo_line, NULL, " ");
        padding--;
    }
    return logo_line;
}

c89str append_output_line(c89str output, c89str logo_line, int max_width, struct ReportLine report,
                          int padding)
{
    int line_len;
    int local_padding;
    line_len = c89str_len(logo_line);
    local_padding = (max_width - line_len) + padding;
    if (local_padding >= 1) {
        logo_line = add_spaces(logo_line, local_padding);
    }
    output = c89str_catf(output, NULL, "%s %s: %s\n", logo_line, report.type, report.text);
    return output;
}

c89str construct_output(struct Logo logo, struct ReportLine reports[], size_t report_count)
{
    c89str output = c89str_new(NULL, "");
    c89str line;
    struct ReportLine report;

    const char *cursor = logo.text;
    size_t logo_remaining = logo.length;
    size_t reports_remaining = report_count;
    size_t line_len;
    size_t row = 0;
    size_t consumed;

    int padding;
    char *padding_text;

    while (logo_remaining > 0) {
        int has_newline =
            (c89str_findn(cursor, logo_remaining, "\n", 1, &line_len) == C89STR_SUCCESS);
        line = c89str_newn(NULL, cursor, line_len);
        if (line == NULL) {
            break;
        };

        if (row < report_count) {
            report = reports[row];
            output = append_output_line(output, line, logo.max_size.width, report, logo.padding);
        } else {
            output = c89str_catf(output, NULL, "%s\n", line);
        }
        c89str_delete(line, NULL);
        consumed = line_len + (has_newline ? 1 : 0);
        cursor += consumed;
        logo_remaining -= consumed;
        row++;
    }
    return output;
}

int main(int argc, char *argv[])
{
    struct Logo logo;
    int print_i;
    struct ReportLine reports[] = { get_release(), get_cpu(), get_shell(),
                                    get_colors(COLOR_BLOCK_UPPER), get_colors(COLOR_BLOCK_LOWER) };
    size_t report_count = sizeof(reports) / sizeof(reports[0]);

    logo = new_logo(LOGO);

    if (logo.text == NULL || sizeof(reports) == 0) {
        printf("Out of memory!\n");
        return 1;
    }

    printf("%s", construct_output(logo, reports, report_count));
    return 0;
}
