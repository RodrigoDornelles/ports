/**
 * @brief An option still at its default stays out of the options file.
 * RetroArch writes every option when a core declares its options again, so
 * a core that does it once its content is read (the content file's
 * [core.options] as the defaults, T6 Club) would find the first values of
 * its first list saved as if the player had picked them, and keep them.
 *
 * @patch core_option_manager.c 1890-1903
 */
void core_option_manager_flush(core_option_manager_t *opt,
      config_file_t *conf)
{
   size_t i;

   for (i = 0; i < opt->size; i++)
   {
      struct core_option *option = (struct core_option*)&opt->opts[i];

      if (option->index == option->default_index)
         config_unset(conf, option->key);
      else
         config_set_string(conf, option->key,
               option->vals->elems[option->index].data);
   }
}
/* @endpatch */
