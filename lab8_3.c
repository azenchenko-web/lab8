#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <time.h>
#include <unistd.h>
#include <pthread.h>

#define NUM_PHILOSOPHERS 5
#define MEALS 3
#define FORK_TIMEOUT_SEC 5

static pthread_mutex_t forks[NUM_PHILOSOPHERS];
static pthread_mutex_t log_mutex = PTHREAD_MUTEX_INITIALIZER;
static char fork_state[NUM_PHILOSOPHERS + 1] = "OOOOO";

static int think_min_ms = 100, think_max_ms = 500;
static int eat_min_ms = 100, eat_max_ms = 500;
static int hold_delay_ms = 0; // затримка між захопленням першої та другої виделки
static int ordered = 0;       // 1 - спочатку виделка з меншим номером

// Потокобезпечний вивід: мітка часу, повідомлення і стан виделок.
// Якщо fork_idx >= 0, стан цієї виделки змінюється на new_state під тим самим м'ютексом.
static void log_event(int fork_idx, char new_state, const char *fmt, ...) {
    char msg[256];
    va_list args;
    va_start(args, fmt);
    vsnprintf(msg, sizeof(msg), fmt, args);
    va_end(args);

    pthread_mutex_lock(&log_mutex);
    if (fork_idx >= 0) {
        fork_state[fork_idx] = new_state;
    }
    struct timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    struct tm tm_info;
    localtime_r(&ts.tv_sec, &tm_info);
    printf("%02d:%02d:%02d.%03ld %s\nСтан виделок %s\n",
           tm_info.tm_hour, tm_info.tm_min, tm_info.tm_sec,
           ts.tv_nsec / 1000000, msg, fork_state);
    fflush(stdout);
    pthread_mutex_unlock(&log_mutex);
}

static void sleep_random_ms(int min_ms, int max_ms, unsigned int *seed) {
    int range = max_ms - min_ms + 1;
    int ms = min_ms + (range > 0 ? (int)(rand_r(seed) % range) : 0);
    usleep((useconds_t)ms * 1000);
}

// Повертає 0, якщо виделку взято, і -1, якщо за тайм-аут її не вдалося взяти
static int take_fork(int id, int fork_idx, const char *side) {
    if (pthread_mutex_trylock(&forks[fork_idx]) == 0) {
        log_event(fork_idx, 'X', "Філософ %d узяв виделку %d (%s).", id, fork_idx + 1, side);
        return 0;
    }
    log_event(-1, 'O', "Філософ %d не зміг узяти виделку %d (%s).", id, fork_idx + 1, side);

    struct timespec deadline;
    clock_gettime(CLOCK_REALTIME, &deadline);
    deadline.tv_sec += FORK_TIMEOUT_SEC;
    if (pthread_mutex_timedlock(&forks[fork_idx], &deadline) == 0) {
        log_event(fork_idx, 'X', "Філософ %d узяв виделку %d (%s).", id, fork_idx + 1, side);
        return 0;
    }
    return -1;
}

static void *philosopher(void *arg) {
    int id = *(int *)arg;
    int left = id - 1;
    int right = id % NUM_PHILOSOPHERS;
    int first = left, second = right;
    if (ordered && right < left) {
        first = right;
        second = left;
    }
    const char *first_side = (first == left) ? "ліву" : "праву";
    const char *second_side = (second == left) ? "ліву" : "праву";
    unsigned int seed = (unsigned int)time(NULL) + (unsigned int)id * 7919u;

    for (int meal = 1; meal <= MEALS; meal++) {
        log_event(-1, 'O', "Філософ %d почав думати.", id);
        sleep_random_ms(think_min_ms, think_max_ms, &seed);

        if (take_fork(id, first, first_side) != 0) {
            log_event(-1, 'O', "Філософ %d не дочекався виделки %d і заснув (потік завершено).",
                      id, first + 1);
            return NULL;
        }
        if (hold_delay_ms > 0) {
            usleep((useconds_t)hold_delay_ms * 1000);
        }
        if (take_fork(id, second, second_side) != 0) {
            log_event(first, 'O', "Філософ %d не дочекався виделки %d, поклав виделку %d і заснув (потік завершено).",
                      id, second + 1, first + 1);
            pthread_mutex_unlock(&forks[first]);
            return NULL;
        }

        log_event(-1, 'O', "Філософ %d почав їсти (порція %d з %d).", id, meal, MEALS);
        sleep_random_ms(eat_min_ms, eat_max_ms, &seed);
        log_event(-1, 'O', "Філософ %d закінчив їсти.", id);

        log_event(first, 'O', "Філософ %d поклав виделку %d (%s).", id, first + 1, first_side);
        pthread_mutex_unlock(&forks[first]);
        log_event(second, 'O', "Філософ %d поклав виделку %d (%s).", id, second + 1, second_side);
        pthread_mutex_unlock(&forks[second]);
    }

    log_event(-1, 'O', "Філософ %d наївся (лапша закінчилась) і пішов.", id);
    return NULL;
}

int main(int argc, char *argv[]) {
    if (argc > 1) {
        hold_delay_ms = atoi(argv[1]);
    }
    if (argc > 2 && strcmp(argv[2], "ordered") == 0) {
        ordered = 1;
    }
    if (hold_delay_ms > 0) {
        think_min_ms = 0;
        think_max_ms = 50;
    }

    printf("Режим: затримка між виделками %d мс, упорядкований захват: %s\n\n",
           hold_delay_ms, ordered ? "так" : "ні");

    pthread_t threads[NUM_PHILOSOPHERS];
    int ids[NUM_PHILOSOPHERS];

    for (int i = 0; i < NUM_PHILOSOPHERS; i++) {
        pthread_mutex_init(&forks[i], NULL);
    }
    for (int i = 0; i < NUM_PHILOSOPHERS; i++) {
        ids[i] = i + 1;
        if (pthread_create(&threads[i], NULL, philosopher, &ids[i]) != 0) {
            perror("pthread_create");
            return 1;
        }
    }
    for (int i = 0; i < NUM_PHILOSOPHERS; i++) {
        pthread_join(threads[i], NULL);
    }

    printf("\nУсі філософи завершили роботу.\n");
    return 0;
}