#include <windows.h>
#include <stdio.h>

typedef struct{
    char value;
    int end;
} Cell;

typedef struct{
    Cell cells[128];
    int readIndex;
    int writeIndex;
} Ring;

typedef struct{
    Ring ring1;
    Ring ring2;
    Ring ring3;
} SharedMemory;

void RingWrite(Ring *ring, HANDLE empty, HANDLE full, char symbol, int end){
    WaitForSingleObject(empty, INFINITE);

    ring->cells[ring->writeIndex].value = symbol;
    ring->cells[ring->writeIndex].end = end;

    ring->writeIndex = (ring->writeIndex + 1) % 128;

    ReleaseSemaphore(full, 1, NULL);
}

Cell RingRead(Ring *ring, HANDLE empty, HANDLE full){
    WaitForSingleObject(full, INFINITE);

    Cell result = ring->cells[ring->readIndex];

    ring->readIndex = (ring->readIndex + 1) % 128;

    ReleaseSemaphore(empty, 1, NULL);

    return result;
}

typedef struct{
    SharedMemory *memory;
    HANDLE empty;
    HANDLE full;
} ReaderArgs;

DWORD WINAPI ReaderThread(LPVOID param){
    ReaderArgs *args = (ReaderArgs*)param;

    while(1){
        Cell cell = RingRead(&args->memory->ring3, args->empty, args->full);

        if (cell.end){
            break;
        }

        putchar(cell.value);
        fflush(stdout);
    }

    return 0;
}

int main(){
    HANDLE mapping = CreateFileMappingA(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, sizeof(SharedMemory), "Local\\SharedMemory");

    if (mapping == NULL){
        printf("CreateFileMapping failed\n");
        return 1;
    }

    SharedMemory *memory = MapViewOfFile(mapping, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(SharedMemory));

    if (memory == NULL){
        printf("MapViewOfFile failed\n");
        CloseHandle(mapping);
        return 1;
    }

    memory->ring1.readIndex = 0;
    memory->ring1.writeIndex = 0;
    memory->ring2.readIndex = 0;
    memory->ring2.writeIndex = 0;
    memory->ring3.readIndex = 0;
    memory->ring3.writeIndex = 0;

    HANDLE empty1 = CreateSemaphoreA(NULL, 128, 128, "Local\\Empty1");
    HANDLE full1  = CreateSemaphoreA(NULL, 0, 128, "Local\\Full1");
    HANDLE empty2 = CreateSemaphoreA(NULL, 128, 128, "Local\\Empty2");
    HANDLE full2  = CreateSemaphoreA(NULL, 0, 128, "Local\\Full2");
    HANDLE empty3 = CreateSemaphoreA(NULL, 128, 128, "Local\\Empty3");
    HANDLE full3  = CreateSemaphoreA(NULL, 0, 128, "Local\\Full3");

    if (!empty1 || !full1 || !empty2 || !full2 || !empty3 || !full3){
        printf("Semaphore creation failed\n");
        return 1;
    }

    STARTUPINFOA si1 = {0};
    STARTUPINFOA si2 = {0};

    si1.cb = sizeof(si1);
    si2.cb = sizeof(si2);

    PROCESS_INFORMATION pi1 = {0};
    PROCESS_INFORMATION pi2 = {0};

    if (!CreateProcessA(NULL, "child1.exe", NULL, NULL, FALSE, 0, NULL, NULL, &si1, &pi1)){
        printf("Child1 creation failed\n");
        return 1;
    }

    if (!CreateProcessA(NULL, "child2.exe", NULL, NULL, FALSE, 0, NULL, NULL, &si2, &pi2)){
        printf("Child2 creation failed\n");
        return 1;
    }

    ReaderArgs args;
    args.memory = memory;
    args.empty = empty3;
    args.full = full3;

    HANDLE reader = CreateThread(NULL, 0, ReaderThread, &args, 0, NULL);

    if (reader == NULL){
        printf("Reader thread creation failed\n");
        return 1;
    }

    char ch;

    while ((ch = getchar()) != EOF){
        RingWrite(&memory->ring1, empty1, full1, ch, 0);
    }

    RingWrite(&memory->ring1, empty1, full1, 0, 1);

    WaitForSingleObject(reader, INFINITE);
    WaitForSingleObject(pi1.hProcess, INFINITE);
    WaitForSingleObject(pi2.hProcess, INFINITE);

    CloseHandle(reader);

    CloseHandle(pi1.hProcess);
    CloseHandle(pi1.hThread);

    CloseHandle(pi2.hProcess);
    CloseHandle(pi2.hThread);

    CloseHandle(empty1);
    CloseHandle(full1);
    CloseHandle(empty2);
    CloseHandle(full2);
    CloseHandle(empty3);
    CloseHandle(full3);

    UnmapViewOfFile(memory);
    CloseHandle(mapping);

    return 0;
}