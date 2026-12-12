#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>
#include <pthread.h>

typedef struct {
    int id;
    const char *text;
} ThreadData;

static void *worker(void *arg) {
    ThreadData *data = (ThreadData *)arg;
    for (int i = 1; i <= 3; i++) {
        printf("Потік %d: %s (рядок %d)\n", data->id, data->text, i);
        usleep(200000);
    }
    return NULL;
}

static void *infinite_worker(void *arg) {
    (void)arg;
    while (1) {
        printf("Потік 4 працює і робить затримку...\n");
        sleep(1 + rand() % 3);
    }
    return NULL;
}

int main(void) {
    pthread_t threads[4];
    ThreadData data[3] = {
        {1, "Перше текстове повідомлення"},
        {2, "Друге текстове повідомлення"},
        {3, "Трете текстове повідомлення"}
    };

    srand((unsigned)time(NULL));

    for (int i = 0; i < 3; i++) {
        if (pthread_create(&threads[i], NULL, worker, &data[i]) != 0) {
            perror("pthread_create");
            return 1;
        }
    }
    if (pthread_create(&threads[3], NULL, infinite_worker, NULL) != 0) {
        perror("pthread_create");
        return 1;
    }

    sleep(2);
    printf("\n[Головний потік]: Минуло 2 секунди. Примусове скасування 4-го потоку (pthread_cancel)...\n");
    pthread_cancel(threads[3]);

    for (int i = 0; i < 3; i++) {
        pthread_join(threads[i], NULL);
    }

    void *status;
    pthread_join(threads[3], &status);

    printf("\n--- Результат перевірки статусу 4-го потоку ---\n");
    if (status == PTHREAD_CANCELED) {
        printf("[УСПІХ]: Статус 4-го потоку дорівнює PTHREAD_CANCELED.\n");
    } else {
        printf("[ПОМИЛКА]: Статус 4-го потоку не дорівнює PTHREAD_CANCELED.\n");
    }
    return 0;
}