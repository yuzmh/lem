typedef struct { double at[512][512]; } matrix;
static matrix one;
static void multiply(const matrix *restrict a, const matrix *restrict b, matrix *restrict c) {
    for (int i = 0; i < 512; i++)
        for (int k = 0; k < 512; k++) {
            double x = a->at[i][k];
            for (int j = 0; j < 512; j++) c->at[i][j] += x * b->at[k][j];
        }
}
int main(void) {
    static matrix c;
    for (int i = 0; i < 512 * 512; i++) one.at[i / 512][i % 512] = 1;
    for (int i = 0; i < 20; i++) multiply(&one, &one, &c);
    return c.at[511][511] != 10240;
}
