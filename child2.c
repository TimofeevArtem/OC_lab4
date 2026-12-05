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

    HANDLE empty2 = OpenSemaphoreA(SEMAPHORE_ALL_ACCESS, FALSE, "Local\\Empty2");
    HANDLE full2  = OpenSemaphoreA(SEMAPHORE_ALL_ACCESS, FALSE, "Local\\Full2");
    HANDLE empty3 = OpenSemaphoreA(SEMAPHORE_ALL_ACCESS, FALSE, "Local\\Empty3");
    HANDLE full3  = OpenSemaphoreA(SEMAPHORE_ALL_ACCESS, FALSE, "Local\\Full3");

    if (!empty2 || !full2 || !empty3 || !full3){
        if (empty2 != NULL){
            CloseHandle(empty2);
        }
        if (full2 != NULL){
            CloseHandle(full2);
        }
        if (empty3 != NULL){
            CloseHandle(empty3);
        }
        if (full3 != NULL){
            CloseHandle(full3);
        }

        UnmapViewOfFile(memory);
        CloseHandle(mapping);

        return 1;
    }

    int fl = 0;

    while(1){
        Cell cell = RingRead(&memory->ring2, empty2, full2);

        if (cell.end){
            RingWrite(&memory->ring3, empty3, full3, 0, 1);
            break;
        }

        if (cell.value == ' '){
            if (fl){
                continue;
            }

            fl = 1;
        }
        else{
            fl = 0;
        }

        RingWrite(&memory->ring3, empty3, full3, cell.value, 0);
    }

    CloseHandle(empty2);
    CloseHandle(full2);
    CloseHandle(empty3);
    CloseHandle(full3);

    UnmapViewOfFile(memory);
    CloseHandle(mapping);

    return 0;
}