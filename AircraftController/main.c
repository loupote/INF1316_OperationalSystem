#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/shm.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <math.h>
#include <signal.h>
#include <string.h> // Para strerror
#include <errno.h>  // Para errno

#include "mylib.h" // Inclui nossas flags e estruturas

int main(int argc, char *argv[]) {
    int num_aeronave = atoi(argv[1]);
    int *pidarray = (int *)malloc(num_aeronave * sizeof(int)); // Marcar -1 quando o aviao tiver pousado
    int *seg_id = (int *)malloc(num_aeronave * sizeof(int));
    if (seg_id == NULL || pidarray == NULL) {
        perror("Erro na alocação de memória para pidarray/seg_id");
        exit(EXIT_FAILURE);
    }

    float periodo_timesharing = TIME_SHARING; // Aumentei um pouco para facilitar a visualização


    int pouso_shmid = shmget(IPC_PRIVATE, sizeof(int), IPC_CREAT | IPC_EXCL | S_IRUSR | S_IWUSR);
    if (pouso_shmid == -1) {
        fprintf(stderr, "shmget pouso_shmid: %s\n", strerror(errno));
        exit(EXIT_FAILURE);
    }
    int *contador_pouso = (int *)shmat(pouso_shmid, 0, 0);
    if (contador_pouso == (void *)-1) {
        fprintf(stderr, "shmat contador_pouso: %s\n", strerror(errno));
        shmctl(pouso_shmid, IPC_RMID, 0);
        exit(EXIT_FAILURE);
    }
    *contador_pouso = 0;



    int tempo_global_shm_id = shmget(IPC_PRIVATE, sizeof(int), IPC_CREAT | IPC_EXCL | S_IRUSR | S_IWUSR);
    if (tempo_global_shm_id == -1) {
        fprintf(stderr, "shmget tempo_global_shm_id: %s\n", strerror(errno));
        exit(EXIT_FAILURE);
    }
    int *tempo_global_simulacao = (int *)shmat(tempo_global_shm_id, 0, 0);
    if (tempo_global_simulacao == (void *)-1) {
        fprintf(stderr, "shmat tempo_global_simulacao: %s\n", strerror(errno));
        shmctl(tempo_global_shm_id, IPC_RMID, 0);
        exit(EXIT_FAILURE);
    }
    *tempo_global_simulacao = 0;

    Aeronave *aviao_shm_ptr; // Ponteiro para a aeronave na memória compartilhada

    // --- Loop para criar os processos filhos (Aeronaves) ---
    for (int i = 0; i < num_aeronave; i++) {
        seg_id[i] = shmget(IPC_PRIVATE, sizeof(Aeronave), IPC_CREAT | IPC_EXCL | S_IRUSR | S_IWUSR);
        if (seg_id[i] == -1) {
            fprintf(stderr, "shmget aeronave %d: %s\n", i, strerror(errno));
            // Limpeza antes de sair
            for (int k = 0; k < i; k++) shmctl(seg_id[k], IPC_RMID, 0);
            shmctl(tempo_global_shm_id, IPC_RMID, 0);
            free(pidarray); free(seg_id);
            exit(EXIT_FAILURE);
        }

        pidarray[i] = fork();
        if (pidarray[i] < 0) {
            perror("fork");
            // Limpeza antes de sair
            for (int k = 0; k <= i; k++) shmctl(seg_id[k], IPC_RMID, 0);
            shmctl(tempo_global_shm_id, IPC_RMID, 0);
            free(pidarray); free(seg_id);
            exit(EXIT_FAILURE);

        } else if (pidarray[i] == 0) { // --- Código do Processo Filho (Aeronave) ---

            // Configurar os manipuladores de sinal para este filho
            signal(SIGCONT, handle_sigcont);
            signal(SIGUSR1, handle_sigusr1);
            signal(SIGUSR2, handle_sigusr2);

            // Anexar à sua memória compartilhada para definir dados iniciais
            aviao_shm_ptr = (Aeronave *)shmat(seg_id[i], 0, 0);
            if (aviao_shm_ptr == (void *)-1) {
                perror("Filho: shmat inicial");
                exit(EXIT_FAILURE); // Filho não pode continuar
            }

            srand(getpid()); // seed do random
            definaviao(aviao_shm_ptr, NUM_VIRGULA);

            printf("AERONAVE %d (PID %d): Criada. Lado: %c, Pista: %02d, Atraso: %ds, Pos Inicial: (%.2f, %.2f), VelRed: %d\n",
                   i + 1, getpid(), (int)aviao_shm_ptr->posinit.x ? 'E' : 'W', aviao_shm_ptr->pista, aviao_shm_ptr->atraso,
                   aviao_shm_ptr->posinit.x, aviao_shm_ptr->posinit.y, aviao_shm_ptr->velocidade_reduzida);

            shmdt(aviao_shm_ptr); // Desanexa por enquanto, vai reanexar no loop

            // --- Loop Principal da Aeronave ---
            while (1) {
                pause(); // Pausa até que um sinal seja entregue e seu handler retorne

                // -- A aeronave acordou por causa de um sinal --

                // Reanexar à memória compartilhada para ler/modificar seus dados
                aviao_shm_ptr = (Aeronave *)shmat(seg_id[i], 0, 0);
                if (aviao_shm_ptr == (void *)-1) {
                    perror("Filho: shmat no loop");
                    exit(EXIT_FAILURE); // Não pode continuar se não acessar seus dados
                }

                // 1. Verificar se foi SIGUSR1 (bandeirinha de velocidade)
                if (g_flag_sigusr1_recebido == 1) {
                    aviao_shm_ptr->velocidade_reduzida = !aviao_shm_ptr->velocidade_reduzida; // Toggle
                    printf("AERONAVE %d (PID %d): SIGUSR1! Velocidade Reduzida: %s\n",
                           i + 1, getpid(), aviao_shm_ptr->velocidade_reduzida ? "SIM" : "NÃO");
                    g_flag_sigusr1_recebido = 0; // Abaixa a bandeirinha
                }

                // 2. Verificar se foi SIGUSR2 (bandeirinha de pista)
                if (g_flag_sigusr2_recebido == 1) {
                    int pista_antiga = aviao_shm_ptr->pista;
                    // Usa a posição inicial X para saber se veio do Oeste (posinit.x ~1.0) ou Leste (posinit.x ~0.0)
                    int veio_do_oeste = (aviao_shm_ptr->posinit.x > 0.5);
                    aviao_shm_ptr->pista = obter_pista_alternativa_simples(pista_antiga, veio_do_oeste);
                    aviao_shm_ptr->trocou_pista = 1;
                    printf("AERONAVE %d (PID %d): SIGUSR2! Pista alterada de %02d para %02d\n",
                           i + 1, getpid(), pista_antiga, aviao_shm_ptr->pista);
                    g_flag_sigusr2_recebido = 0; // Abaixa a bandeirinha
                }

                // 3. Verificar se foi SIGCONT (bandeirinha para continuar voando)
                if (flag_sigcont_recebido == 1) {
                    if (aviao_shm_ptr->atraso > 0) {
                        aviao_shm_ptr->atraso--;
                        printf("AERONAVE %d (PID %d): Atraso %ds. Pos (%.2f, %.2f) Pista %02d VelRed:%d T:%d\n",
                               i + 1, getpid(), aviao_shm_ptr->atraso,
                               aviao_shm_ptr->posatual.x, aviao_shm_ptr->posatual.y,
                               aviao_shm_ptr->pista, aviao_shm_ptr->velocidade_reduzida, *tempo_global_simulacao);
                    } else {
                        // Condição de chegada: bem próximo de (0.5, 0.5)
                        if (fabs(aviao_shm_ptr->posatual.x - 0.5) < 0.01 && fabs(aviao_shm_ptr->posatual.y - 0.5) < 0.001) {
                            printf("AERONAVE %d (PID %d): POUSOU na pista %02d! Pos Final (%.2f, %.2f)\n",
                                   i + 1, getpid(), aviao_shm_ptr->pista,
                                   aviao_shm_ptr->posatual.x, aviao_shm_ptr->posatual.y);
                            (*contador_pouso)++;
                            shmdt(aviao_shm_ptr);
                            exit(EXIT_SUCCESS); // Aeronave termina sua execução
                        }

                        voar(aviao_shm_ptr); // Atualiza a posição
                        printf("AERONAVE %d (PID %d): Voando... Pos (%.2f, %.2f) Pista %02d VelRed:%d T:%d\n",
                               i + 1, getpid(), aviao_shm_ptr->posatual.x, aviao_shm_ptr->posatual.y,
                               aviao_shm_ptr->pista, aviao_shm_ptr->velocidade_reduzida, *tempo_global_simulacao);
                    }
                    flag_sigcont_recebido = 0; // Abaixa a bandeirinha do SIGCONT, espera o próximo
                }
                shmdt(aviao_shm_ptr); // Desanexa após usar
            } // Fim do while(1) do filho
        } // Fim do if (pidarray[i] == 0)
    } // Fim do for de criação de filhos

    // --- Código do Processo Pai (Controlador) ---
    signal(SIGTSTP, SIG_DFL);
    signal(SIGCONT, handle_sigcont_pai);
    printf("\nVocê pode pausar o processo a qualquer momento, pressionando ctrl-z \n");
    printf("Você pode retomar o processo copiando: kill -s SIGCONT %d e colando no console\n\n", getpid());
    sleep(1); // Dá um tempo para os filhos se configurarem e imprimirem msg inicial
    printf("\nCONTROLADOR: Aeronaves criadas. Iniciando simulação...\n");


    int ciclo_controlador = 1;
    int aeronaves_ativas = num_aeronave;
    // 
    while (aeronaves_ativas > 0) {
        printf("\n * CONTROLADOR: Ciclo %d, Tempo Simu: %d, Aeronaves Ativas: %d\n",
               ciclo_controlador, *tempo_global_simulacao, aeronaves_ativas);

        // --- Detecção de Risco e Envio de Sinais ---
        for (int i = 0; i < num_aeronave; i++) {
            if (pidarray[i] == -1) continue; // Filho já terminou

            Aeronave *aviao_i = (Aeronave *)shmat(seg_id[i], 0, 0);
            if (aviao_i == (void *)-1) {
                if (errno == EINVAL || errno == EIDRM) pidarray[i] = -1; // shmid não existe mais
                else perror("Pai: shmat aviao_i na detecção de risco");
                continue;
            }
            // Se já pousou, não considerar para colisão
            if (fabs(aviao_i->posatual.x - 0.5) < 0.001 && fabs(aviao_i->posatual.y - 0.5) < 0.001) {
                shmdt(aviao_i);
                continue;
            }

            for (int j = i + 1; j < num_aeronave; j++) {
                if (pidarray[j] == -1) continue; // Filho já terminou

                Aeronave *aviao_j = (Aeronave *)shmat(seg_id[j], 0, 0);
                if (aviao_j == (void *)-1) {
                    if (errno == EINVAL || errno == EIDRM) pidarray[j] = -1;
                    else perror("Pai: shmat aviao_j na detecção de risco");
                    shmdt(aviao_i); // Não esquecer de desanexar o i
                    continue; // Vai para o próximo j
                }
                if (fabs(aviao_j->posatual.x - 0.5) < 0.01 && fabs(aviao_j->posatual.y - 0.5) < 0.01) {
                    shmdt(aviao_j);
                    continue; // Aviao j já pousou
                }


                // Condição de Risco (simplificada): Mesma pista E muito próximos
                // (0.1 em X E 0.1 em Y, conforme enunciado)
                int em_risco = (aviao_i->pista == aviao_j->pista) &&
                               (fabs(aviao_i->posatual.x - aviao_j->posatual.x) <= 0.1) &&
                               (fabs(aviao_i->posatual.y - aviao_j->posatual.y) <= 0.1);

                if (em_risco) {
                    printf("CONTROLADOR: RISCO! Aviao %d (P%02d, VRed%d) e Aviao %d (P%02d, VRed%d)\n",
                           i + 1, aviao_i->pista, aviao_i->velocidade_reduzida,
                           j + 1, aviao_j->pista, aviao_j->velocidade_reduzida);

                    // Estratégia de Ação (Simples):
                    // 1. Se avião J não tem velocidade reduzida, manda SIGUSR1 para ele.
                    // 2. Senão, se avião I não tem velocidade reduzida, manda SIGUSR1 para ele.
                    // 3. Se ambos têm velocidade reduzida, manda SIGUSR2 para avião J (mudar pista).
                    if (pidarray[j] != -1 && aviao_j->velocidade_reduzida == 0) {
                        printf("CONTROLADOR: Enviando SIGUSR1 para Aviao %d (PID %d)\n", j + 1, pidarray[j]);
                        kill(pidarray[j], SIGUSR1);
                    } else if (pidarray[i] != -1 && aviao_i->velocidade_reduzida == 0) {
                        printf("CONTROLADOR: Enviando SIGUSR1 para Aviao %d (PID %d)\n", i + 1, pidarray[i]);
                        kill(pidarray[i], SIGUSR1);
                    } else if (pidarray[j] != -1 && !aviao_j->trocou_pista) { // Ambos reduzidos, tenta mudar pista de J
                        printf("CONTROLADOR: Enviando SIGUSR2 para Aviao %d (PID %d)\n", j + 1, pidarray[j]);
                        kill(pidarray[j], SIGUSR2);
                    } else if (pidarray[i] != -1 && !aviao_i->trocou_pista) { // Ambos reduzidos, tenta mudar pista de J
                        printf("CONTROLADOR: Enviando SIGUSR2 para Aviao %d (PID %d)\n", j + 1, pidarray[j]);
                        kill(pidarray[i], SIGUSR2);
                        aviao_i->trocou_pista = 1;
                    } else { // Vai ter que terminar um aviao com força
                        int choose = rand() % 2;
                        choose = choose ? i : j;
                        printf("CONTROLADOR: Enviando SIGKILL para Aviao %d (PID %d)\n", choose + 1, pidarray[choose]);
                        kill(pidarray[choose], SIGKILL);
                    }
                    // Pequena pausa para os sinais serem processados e o estado mudar
                    // antes da próxima rodada de TimeSharing ou detecção.
                    usleep(50000); // 50ms
                }
                shmdt(aviao_j);
            }
            shmdt(aviao_i);
        }

        // --- TimeSharing (Round Robin) ---
        int contagem_ainda_ativos_neste_ciclo = 0;
        for (int i = 0; i < num_aeronave; i++) {
            if (pidarray[i] == -1) { // Checa se o filho já não terminou
                continue;
            }

            // Verificar se o filho terminou usando waitpid com WNOHANG
            int status_filho;
            pid_t resultado_wait = waitpid(pidarray[i], &status_filho, WNOHANG);

            if (resultado_wait == pidarray[i]) { // Filho terminou
                printf("CONTROLADOR: Aeronave %d (PID %d) terminou.\n", i + 1, pidarray[i]);
                shmctl(seg_id[i], IPC_RMID, 0); // Libera memória compartilhada da aeronave
                pidarray[i] = -1; // Marca como terminado
                aeronaves_ativas--;
            } else if (resultado_wait == 0) { // Filho ainda está rodando
                contagem_ainda_ativos_neste_ciclo++;
                // Envia SIGCONT para o filho continuar por um tempo
                // printf("CONTROLADOR: Enviando SIGCONT para Aeronave %d (PID %d)\n", i + 1, pidarray[i]);
                if (kill(pidarray[i], SIGCONT) == -1 && errno != ESRCH) {
                    perror("Pai: kill SIGCONT"); // ESRCH = No such process (já terminou)
                }

                usleep(periodo_timesharing * 1000000); // Time_sharing: deixa o filho rodar

                // Envia SIGSTOP para pausar o filho
                // printf("CONTROLADOR: Enviando SIGSTOP para Aeronave %d (PID %d)\n", i + 1, pidarray[i]);
                if (kill(pidarray[i], SIGSTOP) == -1 && errno != ESRCH) {
                    perror("Pai: kill SIGSTOP");
                }
            } else { // Erro no waitpid
                perror("Pai: waitpid no loop de timesharing");
                pidarray[i] = -1; // Assume que deu problema e marca como terminado
                aeronaves_ativas--;
            }
            (*tempo_global_simulacao)++;
        }
        // Atualiza aeronaves_ativas com base nos que realmente rodaram ou foram detectados como ativos
        // A decrementação já é feita quando waitpid confirma o término.
        // Se contagem_ainda_ativos_neste_ciclo for 0 e aeronaves_ativas > 0, significa que todos os
        // restantes terminaram sem o waitpid pegar na mesma iteração. O loop while(aeronaves_ativas > 0) cuidará disso.

        if (aeronaves_ativas == 0 && contagem_ainda_ativos_neste_ciclo > 0) {
            // Isso pode acontecer se o último avião pousar e o waitpid ainda não o coletou
            // mas ele não será mais enviado SIGCONT.
            // Para garantir que o loop while termine, vamos rechecar aeronaves_ativas
            // após uma pequena pausa para dar chance ao waitpid de coletar os últimos.
            usleep(100000); // 0.1s
            int temp_ativos = 0;
            for(int k=0; k<num_aeronave; ++k) if(pidarray[k] != -1) temp_ativos++;
            aeronaves_ativas = temp_ativos;

        }
        if (contagem_ainda_ativos_neste_ciclo == 0) { // Se nenhum avião foi ativado no ciclo
            break; // Sai do loop while se não há mais ninguém para controlar
        }

        ciclo_controlador++;
    }

    printf("\nCONTROLADOR: %d aeronaves sobre %d pousaram nesse aeroporto. Finalizando...\n", *contador_pouso, num_aeronave);


    // --- Limpeza Final ---
    shmdt(tempo_global_simulacao);
    shmctl(tempo_global_shm_id, IPC_RMID, 0);

    shmdt(contador_pouso);
    shmctl(pouso_shmid, IPC_RMID, 0);


    for (int i = 0; i < num_aeronave; i++) {
        if (pidarray[i] != -1) { // Se o processo ainda existe (ou o pai acha que existe)
            kill(pidarray[i], SIGKILL); // Manda matar sem cerimônia
            waitpid(pidarray[i], NULL, 0); // Coleta o processo zumbi
            shmctl(seg_id[i], IPC_RMID, 0); // Garante que a memória seja liberada
        }
    }

    free(pidarray);
    free(seg_id);

    printf("\nCONTROLADOR: Simulação encerrada.\n");
    return 0;
}