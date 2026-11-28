#include<stdio.h>
#include<stddef.h>
#include<stdint.h>
#include<unistd.h>

#define OVERHEAD 16
#define MINBLOCK 32

typedef struct block{
        size_t size;
        size_t pad;
        struct block * prev;
        struct block * next;
}block_t;
static block_t * list = NULL;

static size_t align(size_t n) {
        return (n + 15) & ~(size_t)15;
}
static block_t * find(size_t need) {
    for (block_t * b = list; b != NULL; b = b -> next)
        if (b -> size >= need && (b -> size & 1) == 0) return b;
    return NULL;
}
static void insert_first(block_t * b) {
        b -> prev = NULL;
        b -> next = list;
        if (list) list -> prev = b;
        list = b;
}
static block_t * insert(size_t need){
        if (need > PTRDIFF_MAX - 16) return NULL;
        uintptr_t end = (uintptr_t)sbrk(0);
        size_t gap = align(end) - end;
        void * p = sbrk(gap + need);
        if (p == (void*) - 1) return NULL;
        block_t * b = (block_t *)((char *)p + gap);
        b -> size = need;
        insert_first(b);
        return b;
}
static void remove_block(block_t * b){
        if(b -> prev) b -> prev -> next = b -> next;
        else list = b -> next;
        if(b -> next) b -> next -> prev = b -> prev;
        b -> prev = NULL;
        b -> next = NULL;
}
static void split(block_t * b , size_t need) {
        size_t remain= b -> size - need;
        if (remain < MINBLOCK) return;
        block_t * r = (block_t *)((char *)b + need);
        r -> size = remain;
        b -> size = need;
        insert_first(r);
}
void merge_blocks(block_t * b) {
        for (block_t * a = list; a != NULL;) {
                block_t * tmp = a -> next;
                if (a == (block_t *)((char *)b + b -> size) && (a -> size & 1) == 0) {
                        b -> size = align(b -> size + a -> size);
                        remove_block(a);
                }
                if (b == (block_t *)((char *)a + a -> size) && (b -> size & 1) == 0) {
                        a -> size = align(a -> size + b -> size);
                        b = a;
                        remove_block(a);
                }
                a = tmp;
        }
        insert_first(b);
}
void my_free(void * p) {
        if (p == NULL) return;
        block_t * b = (block_t *)((char *)p - OVERHEAD);
        if (b -> size & 1) {
                b -> size ^= 1;
                merge_blocks(b);
        }
}
static void markused(block_t * b){b -> size |= 1;}
static void * payload(block_t *b){return (char *)b + OVERHEAD;}

void * my_malloc (size_t n) {
        if (n == 0 || n > SIZE_MAX - 64) return NULL;
        size_t need = align(n + OVERHEAD);
        if (need < MINBLOCK) need = MINBLOCK;
        block_t * b = find(need);
        if (!b) b = insert(need);
        if (!b) return NULL;
        remove_block(b);
        split(b , need);
        markused(b);
        return payload(b);
}

int main(void) {
        char * a = (char *)my_malloc(40);
        char * b = (char *)my_malloc(8);
        snprintf(a, 40, "hello");
        printf("a says: %s\n", a);
        printf("a = %p\n", (void *)a);
        printf("b = %p\n", (void *)b);
        printf("distance = %td bytes\n", b - a);
        void * c = my_malloc(40);
        void * d = my_malloc(40);
        my_free(c);
        my_free(d);
        void * e = my_malloc(100);
        printf("%d\n", e == c);
        return 0;
}
