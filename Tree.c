#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h> //bool
#include <assert.h>  //assert
#include <stdarg.h>  // va_list, va_start, va_copy, va_arg, va_end
#include <string.h>   // strlen, memcpy
#include <stdint.h>   // SIZE_MAX
#include <limits.h>    // INT_MAX
#include <errno.h>   // errno, EINTR
#include <fcntl.h>    // open, O_...
#include <sys/types.h>
#include <unistd.h>  // write, close  (дл€ POSIX-интерфейса + MinGW)

#include "keys.c"

typedef int tree_element;
static const char *identifier = "%d";

enum { STRINGIFY_BOX_SIZE = 64 };
enum { IDENTIFIER_BOX_SIZE = 9 + 1 };

#define CLREND "\033[0m"
#define CLRRED "\033[31m"
#define CLRSUCCESS(message) "\033[32m" message CLREND
#define CLRERROR(message) "\033[31m" message CLREND

#define SAFETLYRECORDINGFILESPECIFIED(file_name, ...) SafetlyRecordingFileSpecified(file_name, __VA_ARGS__, (const char *)NULL)

typedef struct TreeNode {
    tree_element data;
    struct TreeNode *Left;
    struct TreeNode *Right;
    struct TreeNode *Parent;
    int (*CompareFunc)(tree_element a, tree_element b);
} TreeNode;

typedef enum MathTreeTypes {OP, NUM, VAR} MathTreeTypes;

typedef enum Operators {ADD, SUB, MUL, DIV} Operators;
const char *Opera[] = {"+%n", "-%n", "*%n", "/%n"};

typedef union MathExprData {
    int value;
    char var;
    Operators op;
} MathExprData;

typedef struct MathExprNode {
    MathTreeTypes type;
    MathExprData data;
    struct MathExprNode *Left;
    struct MathExprNode *Right;
    struct MathExprNode *Parent;
} MathExprNode;

static struct TreeGlobalData {
    char *buf;
    size_t buf_size;
    size_t buf_capacity;
    const char *current_file;
} GlobalData = {
    .buf = NULL,
    .buf_size = 0,
    .buf_capacity = 0,
    .current_file = NULL
};

void Sub16Stop(void) {
    printf("Subparagraph 16 of the Tree Library protocol strictly forbids a failure in recording.\n"
              "Program will initiate self destruct.\n");
    exit(EXIT_FAILURE);
}

//A write, you attempted. But a size of -1, you chose. Acceptable, it is not.
int writeToFile(int fd, const char *messege, size_t size) {
    int res = 0;
    size_t total_unwritten = size;  //временные переменные записи
    const char *p = messege;

    while (total_unwritten > 0) {
        size_t part = total_unwritten;
        if (part > (size_t)INT_MAX) part = (size_t)INT_MAX;
        ssize_t written = write(fd, (void *)p, part);

        if (written == -1) {
            if (errno == EINTR) continue; // сигнал прервал, пробуем снова. пропускаем всЄ ниже и идЄм сразу к while
            perror("write");
            res = 1;
            break;
        }
        if (written == 0) {
            printf(CLRERROR("write: no progress\n"));
            res = 1;
            break;
        }
        p += written;  //сдвигаемс€ на непрочитанное
        total_unwritten -= (size_t)written;
    }
    if (fd != 1)
        if (close(fd) == -1) {perror("close"); res = 1;}

    return res;
}

int writeBufferViaOpen(const char *file_name) {
    int fd = open(file_name, O_WRONLY | O_CREAT | O_APPEND, 0644);
    if (fd == -1) {perror("create file"); return 1;}
    int res = writeToFile(fd, GlobalData.buf, GlobalData.buf_size);
    if (res == 0) {
        if (GlobalData.buf != NULL) GlobalData.buf[0] = '\0';
        GlobalData.buf_size = 0;
    }
    return res;
}

void StrlenErrorSaveProcessViaWriteFileSpecified(const char *file_name, size_t *remain_process, size_t *added_size, const char **str_copy, va_list *args_copy) {
    if (writeBufferViaOpen(file_name)) Sub16Stop();

    for (size_t i = 0; i <= *remain_process && *str_copy != NULL; i++) {
        int fd = open(file_name, O_WRONLY | O_CREAT | O_APPEND, 0644);
        if (fd == -1) {perror("create file"); Sub16Stop();}
        if (writeToFile(fd, *str_copy, strlen(*str_copy))) Sub16Stop();
        *str_copy = va_arg(*args_copy, const char *);
    }
    *remain_process = 0, *added_size = 0;
}

size_t SafetlyFindRecordLen(const char *file_name, const char *messege, va_list args, va_list *args_copy, size_t *added_size, size_t *processed) {
    size_t remain_process = 0;
    const char *str = messege, *str_copy = messege;

    while (str != NULL) {
        size_t len = 0;
        for (; len < SIZE_MAX && str[len] != '\0'; len++);
        if (len >= SIZE_MAX - *added_size) {
            StrlenErrorSaveProcessViaWriteFileSpecified(file_name, &remain_process, added_size, &str_copy, args_copy);(*processed)++;
        }
        else (*added_size) += len, (*processed)++, remain_process++;
        str = va_arg(args, const char *);
    }
    return remain_process;
}

void ReallocErrorSaveProcessViaWriteFileSpecified(const char *file_name, size_t processed, va_list args, const char *str) {
    if (writeBufferViaOpen(file_name)) Sub16Stop();


    for (size_t i = 0; i < processed; i++)
        str = va_arg(args, const char *);
    while (str != NULL) {
        int fd = open(file_name, O_WRONLY | O_CREAT | O_APPEND, 0644);
        if (fd == -1) {perror("create file"); Sub16Stop();}
        if (writeToFile(fd, str, strlen(str))) Sub16Stop();
        str = va_arg(args, const char *);
    }
}

bool SafetlyReallocBuffer(const char *file_name, const char *messege, va_list args, size_t processed, size_t added_size) {
    size_t required_size = GlobalData.buf_size + added_size + 1;

    if (required_size > GlobalData.buf_capacity) {
        size_t new_cap = GlobalData.buf_capacity + (GlobalData.buf_capacity / 2);
        if (new_cap <= GlobalData.buf_capacity || new_cap < required_size) new_cap = required_size;
        if (new_cap < STRINGIFY_BOX_SIZE) new_cap = STRINGIFY_BOX_SIZE;

        char *temp = (char *)realloc(GlobalData.buf, new_cap);
        if (!temp) {
            perror("realloc");
            ReallocErrorSaveProcessViaWriteFileSpecified(file_name, processed, args, messege);
            return 1;
        }
        GlobalData.buf = temp;
        GlobalData.buf_capacity = new_cap;
    }
    return 0;
}

void SafetlyRecordingFileSpecified(const char * file_name, const char * messege, ...) {
    assert(file_name);
    if (GlobalData.current_file && strcmp(GlobalData.current_file, file_name) != 0) {
        if (writeBufferViaOpen(GlobalData.current_file)) Sub16Stop();
    }
    GlobalData.current_file = file_name;
    if (messege == NULL) return;

    va_list args, args_copy;

    size_t added_size = 0, processed = 0, remain_process = 0;

    va_start(args, messege);
    va_copy(args_copy, args);
    remain_process = SafetlyFindRecordLen(file_name, messege, args, &args_copy, &added_size, &processed);
    va_end(args_copy);
    va_end(args);

    if (GlobalData.buf_size == SIZE_MAX || added_size > SIZE_MAX - GlobalData.buf_size - 1)
        if (writeBufferViaOpen(file_name)) Sub16Stop();

    va_start(args, messege);
    if (SafetlyReallocBuffer(file_name, messege, args, processed - remain_process, added_size)) {va_end(args); return;}
    va_end(args);

    va_start(args, messege);
    const char *str = messege;
    for (size_t i = 0; i < processed - remain_process; i++)
        str = va_arg(args, const char *);
    while (str != NULL) {
        size_t len = strlen(str);
        memcpy(GlobalData.buf + GlobalData.buf_size, str, len);
        GlobalData.buf_size += len;
        str = va_arg(args, const char *);
    }
    va_end(args);
    GlobalData.buf[GlobalData.buf_size] = '\0';
    return;
}

char *Stringify(const char *format, ...) { //Ќе использовать несколько раз подр€д без перезаписи! »спользуйте "%d %d %p" в одном вызове
    if (format == NULL) return "";

    va_list args, args_copy;
    va_start(args, format);

    va_copy(args_copy, args);
    int len = vsnprintf(NULL, 0, format, args_copy); //vsprinf дл€ valist
    va_end(args_copy);
    if (len < 0 || len >= STRINGIFY_BOX_SIZE) {
        va_end(args);
        printf("Stringify buffer capacity exceeded. Message will remain unrecorded.\n");
        return "";
    }

    static char message[STRINGIFY_BOX_SIZE] = {0};
    vsnprintf(message, sizeof(message), format, args);
    va_end(args);

    return message;
}

int CompareUpInt(int a, int b) {
    return (a > b) - (a < b);      // не a-b, избегаем переполнени€
}

TreeNode *createTree(tree_element root, int (*CompareFunc)(tree_element a, tree_element b)) {
    TreeNode *node = (TreeNode *)calloc(1, sizeof(TreeNode));
    if (!node) return node;

    node->data = root;
    node->Left = NULL;
    node->Right = NULL;
    node->Parent = NULL;
    node->CompareFunc = CompareFunc;
    return node;
}

TreeNode *addNode1(TreeNode *parent, bool is_right, tree_element data) {
    assert(parent);
    assert(is_right ? parent->Right == NULL : parent->Left == NULL);

    TreeNode *node = (TreeNode *)calloc(1, sizeof(TreeNode));
    if (!node) return node;

    node->data = data;
    node->Left = NULL;
    node->Right = NULL;
    node->Parent = parent;

    if (is_right)
        parent->Right = node;
    else
        parent->Left = node;
    return node;
}

TreeNode *addNode(TreeNode *root, tree_element data) {
    assert(root);
    assert(root->Parent == NULL);
    assert(root->CompareFunc);

    TreeNode *current = root, *parent;
    while (current != NULL) {
        parent = current;
        int comparison = root->CompareFunc(current->data, data);
        if (comparison > 0)
            current = current->Left;
        else if (comparison < 0)
            current = current->Right;
        else
            return NULL;
    }
    TreeNode *node = (TreeNode *)calloc(1, sizeof(TreeNode));
    if (!node) return node;

    node->data = data;
    node->Left = NULL;
    node->Right = NULL;
    node->Parent = parent;
    node->CompareFunc = NULL;

    if ((*root->CompareFunc)(parent->data, data) > 0)
        parent->Left = node;
    else
        parent->Right = node;
    return node;
}

void destroyTree(TreeNode *root) {
    if (!root) return;

    destroyTree(root->Left);
    destroyTree(root->Right);
    free(root);
}

void safetlyRecordingTreeFileSpecified(const char *file_name, const TreeNode *node) {
    assert(file_name);
    if (!node) return;

    SAFETLYRECORDINGFILESPECIFIED(file_name, "(", Stringify(identifier, node->data));

    if (node->Left)
        safetlyRecordingTreeFileSpecified(file_name, node->Left);
    else
        SAFETLYRECORDINGFILESPECIFIED(file_name, "(nil)");

    if (node->Right)
        safetlyRecordingTreeFileSpecified(file_name, node->Right);
    else
        SAFETLYRECORDINGFILESPECIFIED(file_name, "(nil)");

    SAFETLYRECORDINGFILESPECIFIED(file_name, ")");
    return;
}

void dumpRemains(FILE *fp, const char *messege, TreeNode *root, size_t total_read) {
    printf("%s", messege);
    printf("Total read : %zu\n", total_read);
    int ch = fgetc(fp);
    if (ch != EOF) {
        printf(CLRRED"After that programm found some invalid simbols.\n<");
        do {
            putchar(ch);
            ch = fgetc(fp);
        } while (ch != EOF);
        printf(">\n"CLREND);
    }
    fclose(fp);
    destroyTree(root);
    return;
}

TreeNode *getTreeFromFile(const char *file_name) {
    assert(file_name);

    FILE *fp = NULL;
    if (!(fp = fopen(file_name, "r"))) {
        printf(CLRERROR("Open error. Invalid name %s\n\n"), file_name);
        return NULL;
    }

    tree_element data;

    char part[IDENTIFIER_BOX_SIZE];
    int len = snprintf(part, sizeof part, "%s%%n", identifier);

    if (len < 0 || (size_t)len >= sizeof part) {
        printf(CLRERROR("Formatting error or insufficient \"part\" size. \"Part\" needs %d, not %zu bytes\n\n"), len + 1, sizeof(part));
        fclose(fp);
        return NULL;
    }

    size_t total_read = 0;
    int k = 0, j = -1, consumed = 1;     // k - the state of the reader. 0 - left child, 1 - right child, 2 - both read ; j = quan(nil) - quan(data)
    if (fgetc(fp) != '(' || fscanf(fp, part, &data, &consumed) != 1) {
        fclose(fp);
        return NULL;
    }
    total_read = 1 + (size_t)consumed;

    TreeNode *root = createTree(data, NULL);
    if (!root) {
        printf(CLRERROR("Realloc error.\n\n"));
        fclose(fp);
        return NULL;
    }
    TreeNode *current = root;

    while (1) {
        int sim = fgetc(fp);
        if (sim == EOF) {
            dumpRemains(fp, CLRERROR("File have been read. It contains an insufficient number of closing parentheses.\n\n"), root, total_read);
            return NULL;
        }
        total_read++;
        if (sim == ')') {
            if (k != 2) {
                dumpRemains(fp, CLRERROR("Read error. File contains an insufficient number of closing parentheses.\n\n"), root, total_read);
                return NULL;
            }
            if (!current->Parent) {
                if (j != 1) {
                    dumpRemains(fp, CLRERROR("File have been read. It contains an insufficient number of tree children.\n\n"), root, total_read);
                    return NULL;
                }
                dumpRemains(fp, CLRSUCCESS("Tree read successfully.\n\n"), NULL, total_read);
                return root;
            }
            k = (current->Parent->Left == current) ? 1 : 2;
            current = current->Parent;
            continue;
        }
        if (sim != '(' || k == 2) {
            dumpRemains(fp, CLRERROR("Read error. Invalid simbols\n\n"), root, total_read);
            return NULL;
        }
        consumed = 0;
        fscanf(fp, "n%ni%nl%n)%n", &consumed, &consumed, &consumed, &consumed);
        total_read += (size_t)consumed;
        if (consumed == 4) {
            k++, j++;
            continue;
        }
        if (consumed != 0 || fscanf(fp, part, &data, &consumed) != 1) {
            dumpRemains(fp, CLRERROR("Read error. Invalid simbols\n\n"), root, total_read);
            return NULL;
        }
        total_read += (size_t)consumed;
        if (!(current = addNode1(current, k == 1, data))) {
            dumpRemains(fp,CLRERROR("Allocation error.\n"), root, total_read);
            return NULL;
        }
        k = 0, j--;
    }
}

MathExprNode *createExprPart(MathExprData data, MathTreeTypes type) {
    MathExprNode *node = (MathExprNode *)calloc(1, sizeof(MathExprNode));
    if (!node) return node;

    node->type = type;
    node->data = data;
    node->Left = NULL;
    node->Right = NULL;
    node->Parent = NULL;
    return node;
}

MathExprNode *addRightExprPart(MathExprNode *parent, MathExprData data, MathTreeTypes type) {
    assert(parent);
    assert(parent->Right == NULL);

    MathExprNode *node = (MathExprNode *)calloc(1, sizeof(MathExprNode));
    if (!node) return node;

    node->type = type;
    node->data = data;
    node->Left = NULL;
    node->Right = NULL;
    node->Parent = parent;

    parent->Right = node;
    return node;
}

void destroyMathExpr(MathExprNode *root) {
    if (!root) return;

    destroyMathExpr(root->Left);
    destroyMathExpr(root->Right);
    free(root);
}

void safetlyRecordingMathExprFileSpecified(const char *file_name, const MathExprNode *node) {
    assert(file_name);
    if (!node) return;

    if (node->type == OP) {
        SAFETLYRECORDINGFILESPECIFIED(file_name, "(");
        safetlyRecordingMathExprFileSpecified(file_name, node->Left);
        SAFETLYRECORDINGFILESPECIFIED(file_name, Stringify("%c", Opera[node->data.op][0]));
        safetlyRecordingMathExprFileSpecified(file_name, node->Right);
        SAFETLYRECORDINGFILESPECIFIED(file_name, ")");
    }
    if (node->type == NUM) 
        SAFETLYRECORDINGFILESPECIFIED(file_name, "(", Stringify("%d", node->data.value), ")");
    if (node->type == VAR) 
        SAFETLYRECORDINGFILESPECIFIED(file_name, "(", Stringify("%c", node->data.var), ")");
    
    return;
}

void dumpRemainsExpr(FILE *fp, const char *messege, size_t total_read) {
    printf("%s", messege);
    printf("Total read : %zu\n", total_read);
    int ch = fgetc(fp);
    if (ch != EOF) {
        printf(CLRRED"After that programm found some invalid simbols.\n<");
        do {
            putchar(ch);
            ch = fgetc(fp);
        } while (ch != EOF);
        printf(">\n"CLREND);
    }
    fclose(fp);
    return;
}

MathExprNode *getMathExprNode(FILE *fp, size_t *total_read);

MathExprNode *getMathExpressionFromFile(const char *file_name) {
    assert(file_name);

    FILE *fp = NULL;
    if (!(fp = fopen(file_name, "r"))) {
        printf(CLRERROR("Open error. Invalid name %s\n\n"), file_name);
        return NULL;
    }
    size_t total_read = 0;
    int consumed = -1;
    MathExprNode *root = NULL;
    if (fscanf(fp, "(%n", &consumed) != 0 || consumed != 1) {
        dumpRemainsExpr(fp, CLRERROR("First bracket not found.\n\n"), total_read);
        return NULL;
    }
    total_read++;
    if (root = getMathExprNode(fp, &total_read))
        dumpRemainsExpr(fp, CLRSUCCESS("Tree read successfully.\n\n"), total_read);
    else
        dumpRemainsExpr(fp, CLRERROR("Read error. Invalid simbols\n\n"), total_read);
    return root;
}

MathExprNode *getMathExprNode(FILE *fp, size_t *total_read) {
    MathTreeTypes type;
    MathExprData data;
    MathExprNode *current = NULL;
    int consumed = -1;
    bool error = false;

    if (fscanf(fp, "(%n", &consumed) != 0) error = true;
    if (consumed == 1) 
        (*total_read)++, consumed = -1, current = getMathExprNode(fp, total_read), error = !current;
    else {
        if (!error && fscanf(fp, "%d%n", &data.value, &consumed) == 1) {  
            if (consumed != -1) type = NUM;
            else error = true;
        }
        else if (!error && consumed == -1 && fscanf(fp, "%c%n", &data.var, &consumed) == 1 && consumed != -1) 
            type = VAR;
        else error = true;
        if (consumed != -1) (*total_read) += (size_t)consumed, consumed = -1;

        if (!error && fscanf(fp, ")%n", &consumed) == 0 && consumed == 1) { 
            (*total_read)++, consumed = -1;
            if (!(current = createExprPart(data, type))) {
                printf(CLRERROR("Allocation error.\n"));
                error = true;
            }
            else 
                current->type = type, current->data = data;
        }
        else error = true;
        if (!error) return current;
    }
    for (int i = 0; !error && i < sizeof(Opera)/sizeof(Opera[0]); i++) {
        if (fscanf(fp, Opera[i], &consumed) == 0 && consumed == 1) {
            type = OP, data.op = (Operators)i, (*total_read) += (size_t)consumed, consumed = -1;
            if (!(current->Parent = createExprPart(data, type))) {
                printf(CLRERROR("Allocation error.\n"));
                error = true;
            }
            else {
                current->Parent->Left = current, current = current->Parent, current->type = type, current->data = data, error = false;
                break;
            }
        }
        if (i == sizeof(Opera) / sizeof(Opera[0]))
            error = true;
    }
    if (!error && fscanf(fp, "(%n", &consumed) == 0 && consumed == 1) {
        (*total_read)++, consumed = -1;
        if (current->Right = getMathExprNode(fp, total_read)) 
            current->Right->Parent = current;
        else error = true;
    }
    else error = true;
    if (!error && fscanf(fp, ")%n", &consumed) == 0 && consumed == 1) {
        (*total_read)++;
        return current;
    }
    else {
        if (current)
            destroyMathExpr(current);
        return NULL;
    }
}

MathExprNode *newMathExprNode(MathTreeTypes type, MathExprData data, MathExprNode *Left, MathExprNode *Right);

MathExprNode *newMathExprNode(MathTreeTypes type, MathExprData data, MathExprNode *Left, MathExprNode *Right) {
    MathExprNode *node = NULL;
    switch(type) {
        case OP: 
            if (!Left || !Right) {
                destroyMathExpr(Left);
                destroyMathExpr(Right);
                return NULL;
            }

            node = createExprPart(data, type);
            if (!node) return NULL;

            node->Left = Left, node->Left->Parent = node;
            node->Right = Right, node->Right->Parent = node;
            break;
        case NUM:
        case VAR:
            node = createExprPart(data, type);
            break;
        default:
            printf(CLRERROR("newMathExprNode error: unknown type\n"));
            return NULL;
    }
    return node;
}

MathExprNode *copyMathExpr(const MathExprNode *node);

MathExprNode *copyMathExpr(const MathExprNode *node) {
    if (!node) return NULL;

    MathExprNode *copy = createExprPart(node->data, node->type);
    if (!copy) return NULL;

    if (node->Left) {
        copy->Left = copyMathExpr(node->Left);
        if (!copy->Left) {
            destroyMathExpr(copy);
            return NULL;
        }
        copy->Left->Parent = copy;
    }
    if (node->Right) {
        copy->Right = copyMathExpr(node->Right);
        if (!copy->Right) {
            destroyMathExpr(copy);
            return NULL;
        }
        copy->Right->Parent = copy;
    }
    return copy;
}

MathExprNode *diff(const MathExprNode *node);

//DSL
#define _ADD(x, y) newMathExprNode(OP, (MathExprData){.op = ADD}, (x), (y))
#define _SUB(x, y) newMathExprNode(OP, (MathExprData){.op = SUB}, (x), (y))
#define _MUL(x, y) newMathExprNode(OP, (MathExprData){.op = MUL}, (x), (y))
#define _DIV(x, y) newMathExprNode(OP, (MathExprData){.op = DIV}, (x), (y))
#define _NUM(x) newMathExprNode(NUM, (MathExprData){.value = (x)}, NULL, NULL)
#define _VAR(x) newMathExprNode(VAR, (MathExprData){.var = (x)}, NULL, NULL)
#define _DL diff(node->Left)
#define _DR diff(node->Right)
#define _CL copyMathExpr(node->Left)
#define _CR copyMathExpr(node->Right)

MathExprNode *diff(const MathExprNode *node) {
    assert(node);
    switch (node->type) {
        case NUM:
            return _NUM(0);
        case VAR:
            return _NUM(node->data.var == 'x' ? 1 : 0);
        case OP:
            switch (node->data.op) {
                case ADD:
                    return _ADD(_DL, _DR);
                case SUB:
                    return _SUB(_DL, _DR);
                case MUL:
                    return _ADD(_MUL(_DL, _CR), _MUL(_CL, _DR));
                case DIV:
                    return _DIV(_SUB(_MUL(_DL, _CR), _MUL(_CL, _DR)), _MUL(_CR, _CR));
                default:
                    printf(CLRERROR("diff error: unknown operation\n"));
                    return NULL;
            }
        default:
            printf(CLRERROR("diff error: unknown type\n"));
            return NULL;
    }
}

MathExprNode *simplifyMathExpr(MathExprNode *expr) {
    assert(expr);
    if (expr->type != OP) return expr;
    assert(expr->Left && expr->Right);

    expr->Left  = simplifyMathExpr(expr->Left);
    expr->Right = simplifyMathExpr(expr->Right);

    if (expr->type == OP && expr->Left->type == NUM && expr->Right->type == NUM) {
        switch (expr->data.op) {
            case ADD:
                expr->data.value = expr->Left->data.value + expr->Right->data.value;
                break;
            case SUB:
                expr->data.value = expr->Left->data.value - expr->Right->data.value;
                break;
            case MUL:
                expr->data.value = expr->Left->data.value * expr->Right->data.value;
                break;
            case DIV:
                expr->data.value = expr->Left->data.value / expr->Right->data.value;
                break;
            default:
                printf(CLRERROR("simplifyMathExpr error: unknown operation\n"));
                return NULL;
        }
        expr->type = NUM;
        destroyMathExpr(expr->Left);
        destroyMathExpr(expr->Right);
        expr->Left = NULL, expr->Right = NULL;
        return expr;
    }
    else if (expr->type == OP && expr->data.op == MUL && ((expr->Left->type == NUM && expr->Left->data.value == 0) || (expr->Right->type == NUM && expr->Right->data.value == 0))) {
        destroyMathExpr(expr->Left);
        destroyMathExpr(expr->Right);
        expr->Left = NULL, expr->Right = NULL;
        expr->data.value = 0, expr->type = NUM;
        return expr;
    }
    else if (expr->type == OP && expr->data.op == MUL && ((expr->Left->type == NUM && expr->Left->data.value == 1) || (expr->Right->type == NUM && expr->Right->data.value == 1))) {
        MathExprNode *new_expr = (expr->Left->type == NUM && expr->Left->data.value == 1) ? expr->Right : expr->Left;
        new_expr->Parent = expr->Parent;
        (expr->Left->type == NUM && expr->Left->data.value == 1) ? free(expr->Left) : free(expr->Right);
        free(expr);
        return new_expr;
    }
    else if (expr->type == OP && expr->data.op == ADD && ((expr->Left->type == NUM && expr->Left->data.value == 0) || (expr->Right->type == NUM && expr->Right->data.value == 0))) {
        MathExprNode *new_expr = (expr->Left->type == NUM && expr->Left->data.value == 0) ? expr->Right : expr->Left;
        new_expr->Parent = expr->Parent;
        (expr->Left->type == NUM && expr->Left->data.value == 0) ? free(expr->Left) : free(expr->Right);
        free(expr);
        return new_expr;
    }
    else if (expr->type == OP && expr->data.op == SUB && expr->Right->type == NUM && expr->Right->data.value == 0) {
        MathExprNode *new_expr = expr->Left;
        new_expr->Parent = expr->Parent;
        free(expr->Right);
        free(expr);
        return new_expr;
    }
    return expr;
}

/*
//DSL
#define _WAITING_RIGHT (k == 1 && current && current->type == OP && current->Left && !current->Right)
#define _WAITING_CLOSING_PARENTHES (current && current->type == OP && current->Left && current->Right)
#define _THIS_IS_A_SINGLE_LEAF_TREE (depth == 0 && root && (root->type == NUM || root->type == VAR))

MathExprNode *getMathExpressionFromFile(const char *file_name) {
    assert(file_name);

    FILE *fp = NULL;
    if (!(fp = fopen(file_name, "r"))) {
        printf(CLRERROR("Open error. Invalid name %s\n\n"), file_name);
        return NULL;
    }

    MathTreeTypes type;
    MathExprData data;

    size_t total_read = 0;
    int k = 0, consumed = 0, depth = 0;    // k - the state of the reader. 0 - left child, 1 - right child, 2 - both read 

    MathExprNode *current = NULL;
    MathExprNode *root = NULL;

    while (1) {
        int sim = fgetc(fp);
        if (sim == EOF) {
            if (!ferror(fp) && _THIS_IS_A_SINGLE_LEAF_TREE) {
                dumpRemainsExpr(fp, CLRSUCCESS("Tree read successfully.\n\n"), NULL, total_read);
                return root;
            }
            dumpRemainsExpr(fp, CLRERROR("File have been read. It contains an insufficient number of closing parentheses.\n\n"), root, total_read);
            return NULL;
        }
        total_read++;
        if (sim == ')') {
            depth--;
            if (!_WAITING_CLOSING_PARENTHES) {
                dumpRemainsExpr(fp, CLRERROR("Read error. File contains an insufficient number of closing parentheses.\n\n"), root, total_read);
                return NULL;
            }
            if (!current->Parent) {
                if (depth == 0) {
                    dumpRemainsExpr(fp, CLRSUCCESS("Tree read successfully.\n\n"), NULL, total_read);
                    return root;
                }
                if (depth < 0) {
                    dumpRemainsExpr(fp, CLRERROR("Read error. Unexpected ')'.\n"), root, total_read);
                    return NULL;
                }
                k = 1;
                continue;
            }
            if (current->Parent) {
                k = ((current->Parent->Left == current) ? 1 : 2), current = current->Parent;
            }
            continue;
        }
        if (sim == '(') {
            if (!(k == 0 || _WAITING_RIGHT)) {
                dumpRemainsExpr(fp, CLRERROR("Read error. Invalid simbols\n\n"), root, total_read);
                return NULL;
            }
            consumed = -1, depth++;
            while (fscanf(fp, "(%n", &consumed) == 0 && consumed == 1)
                total_read += (size_t)consumed, consumed = -1, depth++, sim = '[';
            consumed = -1;
            if (fscanf(fp, "%d)%n", &data.value, &consumed) == 1) {  
                if (consumed != -1)
                    type = NUM;
                else {
                    dumpRemainsExpr(fp, CLRERROR("Read error. Expected \")\".\n\n"), root, total_read);
                    return NULL;
                }
            }
            else if (consumed == -1 && fscanf(fp, "%c)%n", &data.var, &consumed) == 1 && consumed != -1) 
                type = VAR;
            else {
                if (consumed != -1) 
                    total_read += (size_t)consumed;
                dumpRemainsExpr(fp, CLRERROR("Read error. Invalid simbols\n\n"), root, total_read);
                return NULL;
            }
            depth--, total_read += (size_t)consumed;
            if (k == 0 && !(*((current) ? &current->Left : &current) = createExprPart(data, type))) {
                dumpRemainsExpr(fp, CLRERROR("Allocation error.\n"), root, total_read);
                return NULL;
            }
            if (k == 0 && current->Left) {
                current->Left->Parent = current;
                current = current->Left;
            } 
            if (!root) root = current;
            if (k == 1 && !(current = addRightExprPart(current, data, type))) {
                dumpRemainsExpr(fp, CLRERROR("Allocation error.\n"), root, total_read);
                return NULL;
            }
            k = (k + 1) % 3;
            if (k == 2 && current && current->Parent) {
                if (sim == '[')
                    k = 1;
                else
                    current = current->Parent;
            }
            continue;
        }
        if (k == 0) {
            dumpRemainsExpr(fp, CLRERROR("Read error. Invalid simbols\n\n"), root, total_read);
            return NULL;
        }
        for (int i = 0; i < sizeof(Opera)/sizeof(Opera[0]); i++) {
            if (sim == Opera[i]) {
                if (k == 2 && current && current->Right) 
                    current = current->Right, k = 1;
                type = OP, data.op = (Operators)i;
                if (current->Parent) {
                    if (!(current->Parent->Right = createExprPart(data, type))) {
                        dumpRemainsExpr(fp, CLRERROR("Allocation error.\n"), root, total_read);
                        return NULL;
                    }
                    current->Parent->Right->Parent = current->Parent, current->Parent = current->Parent->Right, current->Parent->Left = current;
                    current = current->Parent;
                    break;
                }
                if (!(root = createExprPart(data, type))) {
                    dumpRemainsExpr(fp, CLRERROR("Allocation error.\n"), current, total_read);
                    return NULL;
                }
                current->Parent = root, root->Left = current;
                current = current->Parent;
                break;
            }
            if (i == sizeof(Opera)/sizeof(Opera[0]) - 1) {
                dumpRemainsExpr(fp, CLRERROR("Read error. Invalid simbols\n\n"), root, total_read);
                return NULL;
            }
        }
    }
}
*/

int choseShortAnswer(void) {
    bool answer = true;

    while(1) {
        printf("\r%s", (answer) ? "["CLRSUCCESS("yes")"] "CLRERROR("no")" " : " "CLRSUCCESS("yes")" ["CLRERROR("no")"]");
        fflush(stdout);
        switch (readKey()) {
            case KEY_RIGHT: answer = false; break;
            case KEY_LEFT: answer = true; break;
            case KEY_ENTER: putchar('\n'); return answer;
            case KEY_ERROR: return KEY_ERROR;
        }
    }
}

bool checkSubTree(TreeNode *node, TreeNode *lower, TreeNode *upper, int (*CompareFunc)(tree_element a, tree_element b)) {
    if (!node) return true;

    if (lower && CompareFunc(lower->data, node->data) >= 0)
        return false;
    if (upper && CompareFunc(node->data, upper->data) >= 0)
        return false;

    return checkSubTree(node->Left, lower, node, CompareFunc) && checkSubTree(node->Right, node, upper, CompareFunc);
}

bool checkTreeStructure(TreeNode *root, int (*CompareFunc)(tree_element a, tree_element b)) {
    assert(root);
    assert(CompareFunc);

    return checkSubTree(root, NULL, NULL, CompareFunc);
}

void akinator(TreeNode *root) {
    TreeNode *current = root;
    while (1) {
        if (current->Left && current->Right) {

            printf("Bigger than ");
            printf(identifier, current->data);
            printf(" ?\n");

            switch (choseShortAnswer()) {
                case true: current = current->Right; continue;
                case false: current = current->Left; continue;
                default: printf(CLRERROR("Read key error. Try again later.\n")); return;
            }
        }
        if (current->Left || current->Right) {
            printf("It is ");
            printf(identifier, current->data);
            printf(" ?\n");

            switch (choseShortAnswer()) {
                case true: printf(CLRSUCCESS("Hooray, I guessed it!\n")); return;
                case false: current = (current->Left) ? current->Left : current->Right;
            }
            continue;
        }
        else {
            printf("It is ");
            printf(identifier, current->data);
            printf(" ?\n");

            switch (choseShortAnswer()) {
                case true: printf(CLRSUCCESS("Hooray, I guessed it!\n")); return;
                case false: {
                    printf("It seems I donТt know the answer. What number did you think of?\n");

                    tree_element new_data;
                    if (scanf(identifier, &new_data) != 1) {
                        printf(CLRERROR("Scanf error. Try again later.\n"));
                        return;
                    }

                    int cmp = CompareUpInt(new_data, current->data);
                    if (cmp == 0) {
                        printf("ThatТs not fair! I guessed it!\n");
                        return;
                    }
                    if (!addNode1(current, (cmp == 1) ? true : false, new_data)) {
                        printf(CLRERROR("Realloc error. Try again later.\n"));
                        return;
                    }
                    if (!checkTreeStructure(root, CompareUpInt)) {
                        printf("It seems youТre not very good at math. Check the correctness of your answers and run it again.\n");
                        destroyTree((cmp > 0) ? current->Right : current->Left);
                        *(cmp > 0 ? &current->Right : &current->Left) = NULL;
                        return;
                    }
                    printf("I wrote it down. Now you wonТt beat me.\n");
                    return;
                }
                default: printf(CLRERROR("Akinator error. Try again later.\n")); return; 
            }
        }
    }
}

void preOrderPrintTree(const TreeNode *node) {
    if (!node) return;

    printf("(");
    printf(identifier, node->data);

    if (node->Left)
        preOrderPrintTree(node->Left);
    else
        printf("(nil)");

    if (node->Right)
        preOrderPrintTree(node->Right);
    else
        printf("(nil)");

    printf(")");
    return;
}

void inOrderPrintTree(const TreeNode *node) {
    if (!node) return;

    printf("(");

    if (node->Left)
        inOrderPrintTree(node->Left);

    printf(identifier, node->data);

    if (node->Right)
        inOrderPrintTree(node->Right);

    printf(")");
    return;
}

void postOrderPrintTree(const TreeNode *node) {
    if (!node) return;

    printf("(");

    if (node->Left)
        postOrderPrintTree(node->Left);

    if (node->Right)
        postOrderPrintTree(node->Right);

    printf(identifier, node->data);

    printf(")");
    return;
}

int main(void) {
    TreeNode *root = createTree(50, CompareUpInt);
    assert(root);
    assert(addNode(root, 20));
    assert(addNode(root, 30));
    assert(addNode(root, 60));
    assert(addNode(root, 52));
    assert(addNode(root, 67));
    preOrderPrintTree(root);
    printf("\n");
    inOrderPrintTree(root);
    printf("\n");
    postOrderPrintTree(root);
    printf("\n");
    FILE *fp = fopen("Tree1.txt", "w");
    if (fp != NULL) fclose(fp);
    else perror("Tree1.txt");
    safetlyRecordingTreeFileSpecified("Tree1.txt", root);
    if (writeBufferViaOpen("Tree1.txt")) Sub16Stop();
    destroyTree(root);
    root = getTreeFromFile("Tree2.txt");
    if (!checkTreeStructure(root, CompareUpInt)) {
        printf("It seems youТre not very good at math. Check the correctness of your tree and run it again.\n");
        destroyTree(root);
        return 1;
    }
    fp = fopen("Tree2.txt", "w");
    if (fp != NULL) fclose(fp);
    akinator(root);
    preOrderPrintTree(root);
    putchar('\n');
    safetlyRecordingTreeFileSpecified("Tree2.txt", root);
    if (writeBufferViaOpen("Tree2.txt")) Sub16Stop();
    destroyTree(root);
    fp = fopen("DiffedExpression.txt", "w");
    if (fp != NULL) fclose(fp);
    MathExprNode *expr = getMathExpressionFromFile("Expression.txt");
    assert(expr);
    MathExprNode *dexpr = diff(expr);
    dexpr = simplifyMathExpr(dexpr);
    safetlyRecordingMathExprFileSpecified("DiffedExpression.txt", dexpr);
    if (writeBufferViaOpen("DiffedExpression.txt")) Sub16Stop();
    dexpr = simplifyMathExpr(dexpr);
    fp = fopen("Expression.txt", "w");
    if (fp != NULL) fclose(fp);
    expr = simplifyMathExpr(expr);
    safetlyRecordingMathExprFileSpecified("Expression.txt", expr);
    if (writeBufferViaOpen("Expression.txt")) Sub16Stop();
    destroyMathExpr(expr);
    destroyMathExpr(dexpr);
    return 0;
}

#ifdef NDEBUG
    #error "NDEBUG must be undefined: assert() contains tree insertion calls."
#endif
