#ifndef _MILAN_VM_H
#define _MILAN_VM_H

#include <stdio.h>

/* Constantes */
#define MAX_PROGRAM_SIZE        65536
#define MAX_MEMORY_SIZE         65536
#define MAX_STACK_SIZE          8192

/* Taille du tas pour les cons cells (chaque cellule = 2 mots) */
#define HEAP_SIZE               10000

/* Tags pour distinguer entiers et pointeurs CONS */
#define CONS_TAG                1
#define TAG_MASK                1
#define IS_CONS(val)            ((val) & CONS_TAG)
#define GET_CONS_ADDR(val)      ((val) & ~TAG_MASK)
#define MAKE_CONS_PTR(addr)     ((addr) | CONS_TAG)

/* NIL est représenté par 0 */
#define NIL_VALUE               0

/* Commandes de la machine virtuelle */
typedef enum {
    NOP = 0,        /* Pas d'opération */
    STOP,           /* Arrêt */
    LOAD,           /* Chargement depuis mémoire données */
    STORE,          /* Écriture en mémoire données */
    BLOAD,          /* Chargement avec décalage */
    BSTORE,         /* Écriture avec décalage */
    PUSH,           /* Empiler */
    POP,            /* Dépiler */
    DUP,            /* Dupliquer sommet */
    INVERT,         /* Changer de signe */
    ADD,            /* Addition */
    SUB,            /* Soustraction */
    MULT,           /* Multiplication */
    DIV,            /* Division entière */
    COMPARE,        /* Comparaison */
    JUMP,           /* Saut inconditionnel */
    JUMP_YES,       /* Saut si sommet != 0 */
    JUMP_NO,        /* Saut si sommet == 0 */
    INPUT,          /* Lire un entier */
    PRINT,          /* Afficher un entier */

    /* Nouvelles instructions pour CMilan */
    CONS,           /* Construire une paire (car, cdr) */
    CAR,            /* Accéder à la tête d'une paire */
    CDR,            /* Accéder à la queue d'une paire */
    ISNIL           /* Tester si NIL */
} operation;

/* Opérations de comparaison */
typedef enum {
    EQ,             /* =  */
    NE,             /* != */
    LT,             /* <  */
    GT,             /* >  */
    LE,             /* <= */
    GE              /* >= */
} compare_type;

/* Structure d'une cellule mémoire de commande */
typedef struct {
    operation operation;
    int arg;
} command;

/* Information sur une commande */
typedef struct opcode_info {
    char* name;
    int need_arg;
} opcode_info;

/* Prototypes */
opcode_info* operation_info(operation op);
void put_command(unsigned int address, operation op, int arg);
void run();
void set_mem(unsigned int address, int value);

#endif