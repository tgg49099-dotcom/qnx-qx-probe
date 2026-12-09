/* Reduced GPIO resource manager for the descriptor-reuse test.
 * French names: gpio-essai = GPIO test, configurer = configure,
 * requete = request, attributs = attributes, contexte = context,
 * gestionnaire = manager.  The console lines stay French so that a replay
 * prints the same bytes as the archived logs ("pr\303\252t" is UTF-8
 * for "ready" with an accent). */
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/iofunc.h>
#include <sys/dispatch.h>
#include <sys/rpi_gpio.h>

static int configurer(resmgr_context_t *ctp, io_msg_t *msg, iofunc_ocb_t *ocb)
{
    if (ctp->offset != 0 || ctp->size != sizeof(rpi_gpio_msg_t))
        return EBADMSG;
    if (msg->i.mgrid != RPI_GPIO_IOMGR || msg->i.subtype != RPI_GPIO_SET_SELECT)
        return ENOSYS;
    if ((ocb->ioflag & _IO_FLAG_WR) == 0)
        return EBADF;

    const rpi_gpio_msg_t *requete = (const void *)&msg->i;
    if (requete->gpio != 17 || requete->value != RPI_GPIO_FUNC_OUT)
        return EINVAL;

    printf("gestionnaire: SET_SELECT gpio=%u value=%u\n",
           requete->gpio, requete->value);
    return EOK;
}

int main(void)
{
    setvbuf(stdout, NULL, _IOLBF, 0);

    dispatch_t *dispatch = dispatch_create();
    if (dispatch == NULL) {
        perror("dispatch_create");
        return EXIT_FAILURE;
    }
    resmgr_connect_funcs_t connect;
    resmgr_io_funcs_t io;
    iofunc_attr_t attributs;
    iofunc_func_init(_RESMGR_CONNECT_NFUNCS, &connect, _RESMGR_IO_NFUNCS, &io);
    iofunc_attr_init(&attributs, S_IFCHR | 0600, NULL, NULL);
    io.msg = configurer;

    if (resmgr_attach(dispatch, NULL, "/dev/gpio/msg", _FTYPE_ANY, 0,
                      &connect, &io, &attributs) == -1) {
        perror("resmgr_attach");
        return EXIT_FAILURE;
    }
    dispatch_context_t *contexte = dispatch_context_alloc(dispatch);
    if (contexte == NULL) {
        perror("dispatch_context_alloc");
        return EXIT_FAILURE;
    }

    puts("gestionnaire: pr\303\252t /dev/gpio/msg");
    while ((contexte = dispatch_block(contexte)) != NULL)
        dispatch_handler(contexte);

    perror("dispatch_block");
    return EXIT_FAILURE;
}
