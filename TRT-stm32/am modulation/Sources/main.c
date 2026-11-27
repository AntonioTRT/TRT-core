#include "mode_selector.h"
#include "launcher.h"

int main(void)
{
    launcher_init();

    while (1)
    {
        launcher_loop();
    }
}
