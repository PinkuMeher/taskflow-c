/*
 * TaskFlow - a small, fast task manager for the terminal, written in C.
 *
 * Tasks are stored in a plain-text file (one task per line, tab separated)
 * so your data stays readable and easy to back up:
 *
 *     id <TAB> done(0/1) <TAB> priority(0=low,1=medium,2=high)
 *        <TAB> due-date(YYYY-MM-DD or -) <TAB> title
 *
 * The data file defaults to ".taskflow.txt" in the current directory and
 * can be changed with the TASKFLOW_FILE environment variable.
 */

#define _POSIX_C_SOURCE 200809L

#include <ctype.h>
#include <errno.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#define DEFAULT_FILE ".taskflow.txt"
#define MAX_TITLE 200
#define MAX_LINE 512

typedef enum {
    PRIORITY_LOW = 0,
    PRIORITY_MEDIUM = 1,
    PRIORITY_HIGH = 2
} Priority;

typedef struct {
    int id;
    bool done;
    Priority priority;
    char due[11]; /* "YYYY-MM-DD" or "-" */
    char title[MAX_TITLE];
} Task;

typedef struct {
    Task *items;
    size_t count;
    size_t capacity;
    int next_id;
} TaskList;

/* ------------------------------------------------------------------ */
/* Small helpers                                                       */
/* ------------------------------------------------------------------ */

static void die(const char *message)
{
    fprintf(stderr, "taskflow: %s\n", message);
    exit(EXIT_FAILURE);
}

static const char *data_file(void)
{
    const char *path = getenv("TASKFLOW_FILE");
    return (path != NULL && path[0] != '\0') ? path : DEFAULT_FILE;
}

static const char *priority_name(Priority priority)
{
    switch (priority) {
    case PRIORITY_HIGH:   return "HIGH";
    case PRIORITY_MEDIUM: return "MED ";
    case PRIORITY_LOW:    return "LOW ";
    }
    return "MED ";
}

static bool parse_priority(const char *text, Priority *out)
{
    if (strcasecmp(text, "high") == 0 || strcmp(text, "3") == 0) {
        *out = PRIORITY_HIGH;
    } else if (strcasecmp(text, "medium") == 0 || strcasecmp(text, "med") == 0 ||
               strcmp(text, "2") == 0) {
        *out = PRIORITY_MEDIUM;
    } else if (strcasecmp(text, "low") == 0 || strcmp(text, "1") == 0) {
        *out = PRIORITY_LOW;
    } else {
        return false;
    }
    return true;
}

/* Accept only a real-looking YYYY-MM-DD date (month 1-12, day 1-31). */
static bool valid_due_date(const char *text)
{
    if (strlen(text) != 10 || text[4] != '-' || text[7] != '-') {
        return false;
    }
    for (int i = 0; i < 10; i++) {
        if (i == 4 || i == 7) {
            continue;
        }
        if (!isdigit((unsigned char)text[i])) {
            return false;
        }
    }
    int month = (text[5] - '0') * 10 + (text[6] - '0');
    int day = (text[8] - '0') * 10 + (text[9] - '0');
    return month >= 1 && month <= 12 && day >= 1 && day <= 31;
}

/* Titles are stored tab-separated, so tabs and newlines become spaces. */
static void sanitize_title(char *title)
{
    for (char *p = title; *p != '\0'; p++) {
        if (*p == '\t' || *p == '\n' || *p == '\r') {
            *p = ' ';
        }
    }
}

/* ------------------------------------------------------------------ */
/* Storage                                                             */
/* ------------------------------------------------------------------ */

static void list_push(TaskList *list, const Task *task)
{
    if (list->count == list->capacity) {
        size_t new_capacity = list->capacity == 0 ? 16 : list->capacity * 2;
        Task *grown = realloc(list->items, new_capacity * sizeof *grown);
        if (grown == NULL) {
            die("out of memory");
        }
        list->items = grown;
        list->capacity = new_capacity;
    }
    list->items[list->count++] = *task;
    if (task->id >= list->next_id) {
        list->next_id = task->id + 1;
    }
}

static void load_tasks(TaskList *list)
{
    list->items = NULL;
    list->count = 0;
    list->capacity = 0;
    list->next_id = 1;

    FILE *file = fopen(data_file(), "r");
    if (file == NULL) {
        if (errno == ENOENT) {
            return; /* First run: no tasks yet. */
        }
        die("could not open the data file for reading");
    }

    char line[MAX_LINE];
    while (fgets(line, sizeof line, file) != NULL) {
        line[strcspn(line, "\r\n")] = '\0';
        if (line[0] == '\0') {
            continue;
        }

        Task task;
        memset(&task, 0, sizeof task);
        char *save = NULL;
        char *id = strtok_r(line, "\t", &save);
        char *done = strtok_r(NULL, "\t", &save);
        char *priority = strtok_r(NULL, "\t", &save);
        char *due = strtok_r(NULL, "\t", &save);
        char *title = strtok_r(NULL, "\t", &save);
        if (id == NULL || done == NULL || priority == NULL ||
            due == NULL || title == NULL) {
            continue; /* Skip a damaged line instead of crashing. */
        }

        task.id = atoi(id);
        task.done = strcmp(done, "1") == 0;
        int level = atoi(priority);
        task.priority = (level < 0 || level > 2) ? PRIORITY_MEDIUM
                                                 : (Priority)level;
        snprintf(task.due, sizeof task.due, "%s", due);
        snprintf(task.title, sizeof task.title, "%s", title);
        list_push(list, &task);
    }
    fclose(file);
}

static void save_tasks(const TaskList *list)
{
    /* Write to a temporary file first, then rename, so an interrupted
     * save can never leave a half-written data file behind. */
    char temp_path[MAX_LINE];
    snprintf(temp_path, sizeof temp_path, "%s.tmp", data_file());

    FILE *file = fopen(temp_path, "w");
    if (file == NULL) {
        die("could not open the data file for writing");
    }
    for (size_t i = 0; i < list->count; i++) {
        const Task *task = &list->items[i];
        fprintf(file, "%d\t%d\t%d\t%s\t%s\n", task->id, task->done ? 1 : 0,
                (int)task->priority, task->due, task->title);
    }
    if (fclose(file) != 0 || rename(temp_path, data_file()) != 0) {
        die("could not save the data file");
    }
}

static Task *find_task(TaskList *list, int id)
{
    for (size_t i = 0; i < list->count; i++) {
        if (list->items[i].id == id) {
            return &list->items[i];
        }
    }
    return NULL;
}

/* ------------------------------------------------------------------ */
/* Display                                                             */
/* ------------------------------------------------------------------ */

static void print_task(const Task *task)
{
    printf("  [%s] #%-4d %-4s  due %-10s  %s\n", task->done ? "x" : " ",
           task->id, priority_name(task->priority), task->due, task->title);
}

static int compare_tasks(const void *a, const void *b)
{
    const Task *left = a;
    const Task *right = b;
    if (left->done != right->done) {
        return left->done ? 1 : -1; /* Open tasks first. */
    }
    if (left->priority != right->priority) {
        return (int)right->priority - (int)left->priority; /* High first. */
    }
    int by_due = strcmp(left->due, right->due);
    if (by_due != 0) {
        return by_due;
    }
    return left->id - right->id;
}

/* ------------------------------------------------------------------ */
/* Commands                                                            */
/* ------------------------------------------------------------------ */

static void print_usage(FILE *out)
{
    fprintf(out,
            "TaskFlow - a tiny task manager for your terminal\n"
            "\n"
            "Usage:\n"
            "  taskflow add \"<title>\" [--priority low|medium|high] "
            "[--due YYYY-MM-DD]\n"
            "  taskflow list [--all]\n"
            "  taskflow done <id>\n"
            "  taskflow reopen <id>\n"
            "  taskflow delete <id>\n"
            "  taskflow search <keyword>\n"
            "  taskflow stats\n"
            "  taskflow help\n"
            "\n"
            "Tasks are saved to %s (override with TASKFLOW_FILE).\n",
            data_file());
}

static int command_add(TaskList *list, int argc, char **argv)
{
    if (argc < 1) {
        fprintf(stderr, "taskflow: add needs a title, e.g. "
                        "taskflow add \"Finish C homework\"\n");
        return EXIT_FAILURE;
    }

    Task task;
    memset(&task, 0, sizeof task);
    task.id = list->next_id;
    task.done = false;
    task.priority = PRIORITY_MEDIUM;
    snprintf(task.due, sizeof task.due, "-");
    snprintf(task.title, sizeof task.title, "%s", argv[0]);
    sanitize_title(task.title);
    if (task.title[0] == '\0') {
        fprintf(stderr, "taskflow: the title cannot be empty\n");
        return EXIT_FAILURE;
    }

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--priority") == 0 && i + 1 < argc) {
            if (!parse_priority(argv[++i], &task.priority)) {
                fprintf(stderr, "taskflow: priority must be low, medium "
                                "or high\n");
                return EXIT_FAILURE;
            }
        } else if (strcmp(argv[i], "--due") == 0 && i + 1 < argc) {
            if (!valid_due_date(argv[++i])) {
                fprintf(stderr, "taskflow: due date must look like "
                                "2026-12-31\n");
                return EXIT_FAILURE;
            }
            snprintf(task.due, sizeof task.due, "%s", argv[i]);
        } else {
            fprintf(stderr, "taskflow: unknown option \"%s\"\n", argv[i]);
            return EXIT_FAILURE;
        }
    }

    list_push(list, &task);
    save_tasks(list);
    printf("Added task #%d: %s\n", task.id, task.title);
    return EXIT_SUCCESS;
}

static int command_list(TaskList *list, bool show_all)
{
    if (list->count == 0) {
        printf("No tasks yet. Add one with: taskflow add \"My first task\"\n");
        return EXIT_SUCCESS;
    }

    qsort(list->items, list->count, sizeof(Task), compare_tasks);
    size_t shown = 0;
    for (size_t i = 0; i < list->count; i++) {
        if (!show_all && list->items[i].done) {
            continue;
        }
        print_task(&list->items[i]);
        shown++;
    }
    if (shown == 0) {
        printf("All tasks are done. Nice work!\n");
    }
    return EXIT_SUCCESS;
}

static int command_set_done(TaskList *list, const char *id_text, bool done)
{
    Task *task = find_task(list, atoi(id_text));
    if (task == NULL) {
        fprintf(stderr, "taskflow: no task with id %s\n", id_text);
        return EXIT_FAILURE;
    }
    task->done = done;
    save_tasks(list);
    printf("%s task #%d: %s\n", done ? "Completed" : "Reopened", task->id,
           task->title);
    return EXIT_SUCCESS;
}

static int command_delete(TaskList *list, const char *id_text)
{
    int id = atoi(id_text);
    for (size_t i = 0; i < list->count; i++) {
        if (list->items[i].id == id) {
            printf("Deleted task #%d: %s\n", id, list->items[i].title);
            memmove(&list->items[i], &list->items[i + 1],
                    (list->count - i - 1) * sizeof(Task));
            list->count--;
            save_tasks(list);
            return EXIT_SUCCESS;
        }
    }
    fprintf(stderr, "taskflow: no task with id %s\n", id_text);
    return EXIT_FAILURE;
}

/* Case-insensitive substring check (portable strcasestr replacement). */
static bool contains_ignore_case(const char *haystack, const char *needle)
{
    size_t needle_len = strlen(needle);
    if (needle_len == 0) {
        return true;
    }
    for (const char *start = haystack; *start != '\0'; start++) {
        size_t i = 0;
        while (i < needle_len && start[i] != '\0' &&
               tolower((unsigned char)start[i]) ==
                   tolower((unsigned char)needle[i])) {
            i++;
        }
        if (i == needle_len) {
            return true;
        }
    }
    return false;
}

static int command_search(TaskList *list, const char *keyword)
{
    size_t found = 0;
    for (size_t i = 0; i < list->count; i++) {
        if (contains_ignore_case(list->items[i].title, keyword)) {
            print_task(&list->items[i]);
            found++;
        }
    }
    if (found == 0) {
        printf("No tasks match \"%s\".\n", keyword);
    }
    return EXIT_SUCCESS;
}

static int command_stats(const TaskList *list)
{
    size_t done = 0;
    size_t high_open = 0;
    for (size_t i = 0; i < list->count; i++) {
        if (list->items[i].done) {
            done++;
        } else if (list->items[i].priority == PRIORITY_HIGH) {
            high_open++;
        }
    }
    printf("Tasks: %zu total, %zu open, %zu done, %zu high-priority open\n",
           list->count, list->count - done, done, high_open);
    return EXIT_SUCCESS;
}

int main(int argc, char **argv)
{
    if (argc < 2 || strcmp(argv[1], "help") == 0 ||
        strcmp(argv[1], "--help") == 0 || strcmp(argv[1], "-h") == 0) {
        print_usage(stdout);
        return EXIT_SUCCESS;
    }

    TaskList list;
    load_tasks(&list);
    const char *command = argv[1];
    int result;

    if (strcmp(command, "add") == 0) {
        result = command_add(&list, argc - 2, argv + 2);
    } else if (strcmp(command, "list") == 0) {
        bool show_all = argc > 2 && strcmp(argv[2], "--all") == 0;
        result = command_list(&list, show_all);
    } else if (strcmp(command, "done") == 0 && argc > 2) {
        result = command_set_done(&list, argv[2], true);
    } else if (strcmp(command, "reopen") == 0 && argc > 2) {
        result = command_set_done(&list, argv[2], false);
    } else if (strcmp(command, "delete") == 0 && argc > 2) {
        result = command_delete(&list, argv[2]);
    } else if (strcmp(command, "search") == 0 && argc > 2) {
        result = command_search(&list, argv[2]);
    } else if (strcmp(command, "stats") == 0) {
        result = command_stats(&list);
    } else {
        fprintf(stderr, "taskflow: unknown command \"%s\"\n\n", command);
        print_usage(stderr);
        result = EXIT_FAILURE;
    }

    free(list.items);
    return result;
}
