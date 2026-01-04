// Flags
extern int flag_sigcont_recebido;
extern int g_flag_sigusr1_recebido;
extern int g_flag_sigusr2_recebido;

// Macros
#define TIME_SHARING 0.1
#define ATRASO_MAX 2
#define NUM_VIRGULA 2


// Estrutura de uma posicao (x, y) no plano
typedef struct
{
    float x;
    float y;
} Pos;


// Estrutura de um aeronave
typedef struct
{
    Pos posinit;
    Pos posatual;
    int atraso;
    int pista;
    int trocou_pista;
    int velocidade_reduzida; // 0 para normal, 1 para reduzida
} Aeronave;


// Funçoes handler
void handle_sigcont(int sinal);
void handle_sigusr1(int sinal);
void handle_sigusr2(int sinal);
void handle_sigcont_pai(int sinal);

// Funcoes auxiliares
void definaviao(Aeronave *ptr, int dpsvirgula);
int pistarandomica(int entrada);
float randomvertical(int dpsvirgula);
int obter_pista_alternativa_simples(int pista_atual, int x_inicial_da_aeronave); // Toggle da pista

/**
 * Função para atualizar a posição do aeronave em tempo real
 */
void voar(Aeronave *aviao);
