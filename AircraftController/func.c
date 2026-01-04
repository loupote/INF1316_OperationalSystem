#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/shm.h>
#include <sys/stat.h>
#include <math.h>
#include <signal.h>
#include <unistd.h>

#include "mylib.h"

int g_flag_sigusr1_recebido = 0;
int g_flag_sigusr2_recebido = 0;

// Esta é a flag para o SIGCONT, usada pelo handler handle_sigcont
// e pelo loop do processo filho.
int flag_sigcont_recebido = 0; // Começa em 0, o SIGCONT vai para 1.

/**
 * Função para conhecer o número da pista onde o aeronave quer pousar
 */
int pistarandomica(int entrada)
{
    int rd_num = rand() % 2;
    if (entrada)
    {
        if (rd_num)
        {
            return 27;
        }
        else{
            return 6;
        }
    }
    else
    {
        if (rd_num)
        {
            return 18;
        }
        else{
            return 3;
        }
    }
    return -1;
}

int obter_pista_alternativa_simples(int pista_atual, int x_inicial_da_aeronave) {
    if (x_inicial_da_aeronave == 1) { // Veio do Oeste (pistas 03, 18)
        return (pista_atual == 3) ? 18 : 3;
    } else { // Veio do Leste (pistas 06, 27)
        return (pista_atual == 6) ? 27 : 6;
    }
}

float randomvertical(int dpsvirgula){
    int aux = rand() % ((int)pow(10, dpsvirgula) + 1);
    float res = aux / pow(10, dpsvirgula);
    return res;
}

void definaviao(Aeronave *ptr, int dpsvirgula){
    // Definição da aeronave
    Aeronave aviao;
    Pos inicio;
    inicio.x = rand() % 2;
    inicio.y = randomvertical(dpsvirgula);
    aviao.posinit = inicio;
    aviao.posatual = inicio;
    if ((aviao.pista = pistarandomica(aviao.posinit.x)) == -1){
        perror("definaviao: pistarandomica error");
        return;
    }
    aviao.atraso = rand() % (ATRASO_MAX + 1); // em segundos
    aviao.velocidade_reduzida = 0;
    aviao.trocou_pista = 0;
    *ptr = aviao;
}

void voar(Aeronave *aviao) {
    if (aviao == NULL) {
        perror("voar: aviao pointer is NULL");
        return;
    }

    float passo_horizontal_base = 0.05;
    float passo_horizontal_atual = passo_horizontal_base;

    if (aviao->velocidade_reduzida == 1) {
        passo_horizontal_atual = passo_horizontal_base / 2.0;
    }

    if (aviao->posinit.x > 0.5) { // Vindo do Oeste
        aviao->posatual.x -= passo_horizontal_atual;
    }

    else { // Vindo do Leste (posinit.x = 0.0), se move para X maior (para 0.5)
        aviao->posatual.x += passo_horizontal_atual;
    }

    float diferenca_y_total = 0.5 - aviao->posinit.y;

    if (fabs(aviao->posatual.y - 0.5) > 1e-4) { // Só ajusta se não estiver perto do Y=0.5
        // Ajuste proporcional simples. Queremos que o Y convirja para 0.5.
        // A cada "passo horizontal base", ajustamos uma fração da diferença Y.
        // Se o avião está na metade do caminho horizontal, deve ter corrigido metade do Y.
        float progresso_x_fracao; //Porcentagem de adiantamento até o aeroporto
        if (aviao->posinit.x > 0.5) { // Leste para Centro
            progresso_x_fracao = (aviao->posinit.x - aviao->posatual.x) / (aviao->posinit.x - 0.5);
        } else { // Oeste para Centro
            progresso_x_fracao = (aviao->posatual.x - aviao->posinit.x) / (0.5 - aviao->posinit.x);
        }
        // Garante que a fração esteja entre 0 e 1
        if (progresso_x_fracao < 0) progresso_x_fracao = 0;
        if (progresso_x_fracao > 1) progresso_x_fracao = 1;

        aviao->posatual.y = aviao->posinit.y + diferenca_y_total * progresso_x_fracao;
    }


}


void handle_sigcont(int sinal){
    if (sinal == SIGCONT) {
        flag_sigcont_recebido = 1; // Allows the loop to continue
    }
}

void handle_sigusr1(int sinal) {
    if (sinal == SIGUSR1) {
        // Apenas levanta a bandeirinha. A lógica de toggle da velocidade
        // será feita no loop principal do filho em main.c.
        g_flag_sigusr1_recebido = 1;
        // É importante não fazer muito aqui (como printf)
        // porque manipuladores de sinal têm restrições.
    }
}

// Manipulador para SIGUSR2 (mudar pista)
void handle_sigusr2(int sinal) {
    if (sinal == SIGUSR2) {
        // Apenas levanta a bandeirinha. A lógica de mudar a pista
        // será feita no loop principal do filho em main.c.
        g_flag_sigusr2_recebido = 1;
    }
}

void handle_sigcont_pai(int sinal){
    printf("O controlador voltou!\n");
    sleep(1);
}