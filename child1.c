#include <windows.h>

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

Cell RingRead(Ring *ring, HANDLE empty, HANDLE full){
    WaitForSingleObject(full, INFINITE);

    Cell result = ring->cells[ring->readIndex];

    ring->readIndex = (ring->readIndex + 1) % 128;

    ReleaseSemaphore(empty, 1, NULL);

    return result;
}

void RingWrite(Ring *ring, HANDLE empty, HANDLE full, char symbol, int end){
    WaitForSingleObject(empty, INFINITE);

    ring->cells[ring->writeIndex].value = symbol;
    ring->cells[ring->writeIndex].end = end;

    ring->writeIndex = (ring->writeIndex + 1) % 128;

    ReleaseSemaphore(full, 1, NULL);
}

int main(){
    HANDLE mapping = OpenFileMappingA(FILE_MAP_ALL_ACCESS, FALSE, "Local\\SharedMemory");

    if (mapping == NULL){
        return 1;
    }

    SharedMemory *memory = MapViewOfFile(mapping, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(SharedMemory));

    if (memory == NULL){
        CloseHandle(mapping);
        return 1;
    }

    HANDLE empty1 = OpenSemaphoreA(SEMAPHORE_ALL_ACCESS, FALSE, "Local\\Empty1");
    HANDLE full1 = OpenSemaphoreA(SEMAPHORE_ALL_ACCESS, FALSE, "Local\\Full1");
    HANDLE empty2 = OpenSemaphoreA(SEMAPHORE_ALL_ACCESS, FALSE, "Local\\Empty2");
    HANDLE full2 = OpenSemaphoreA(SEMAPHORE_ALL_ACCESS, FALSE, "Local\\Full2");

    if (empty1 == NULL || full1 == NULL || empty2 == NULL || full2 == NULL){
        if (empty1 != NULL){
            CloseHandle(empty1);
        }
        if (full1 != NULL){
            CloseHandle(full1);
        }
        if (empty2 != NULL){
            CloseHandle(empty2);
        }
        if (full2 != NULL){
            CloseHandle(full2);
        }

        UnmapViewOfFile(memory);
        CloseHandle(mapping);

        return 1;
    }

    while(1){
        Cell cell = RingRead(&memory->ring1, empty1, full1);

        if (cell.end){
            RingWrite(&memory->ring2, empty2, full2, 0, 1);
            break;
        }

        char result = cell.value;

        if (result >= 'A' && result <= 'Z'){
            result = result + ('a' - 'A');
        }

        RingWrite(&memory->ring2, empty2, full2, result, 0);
    }

    CloseHandle(empty1);
    CloseHandle(full1);
    CloseHandle(empty2);
    CloseHandle(full2);

    UnmapViewOfFile(memory);
    CloseHandle(mapping);

    return 0;
}