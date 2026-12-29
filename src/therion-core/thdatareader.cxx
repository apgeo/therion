/**
 * @file thdatareader.cxx
 */
  
/* Copyright (C) 2000 Stacho Mudrak
 * 
 * $Date: $
 * $RCSfile: $
 * $Revision: $
 *
 * -------------------------------------------------------------------- 
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 * 
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301 USA
 * --------------------------------------------------------------------
 */
 
#include "thdatareader.h"
#include "thexception.h"
#include "thobjectsrc.h"
#include "thdataobject.h"
#include "thdatabase.h"
#include "thparse.h"
#include "thcheck.h"
#include "thsurvey.h"

#include <cstring>
#include <format>

unsigned long thdatareader_get_opos(bool inlineid, bool cfgid)
{
  unsigned long opos = 0;
  
  if (inlineid)
    opos |= THOP_INLINE;
  else
    opos &= ~THOP_INLINE;
  
  if (cfgid)
    opos |= THOP_CONFIGURE;
  else
    opos &= ~THOP_CONFIGURE;
  
  return opos;
}


// Check mode: commands which are not data objects.
static const thstok thtt_reader_cmds[] = {
  {"encoding", 1},
  {"equate", 2},
  {"input", 3},
  {"require", 4},
  {"revise", 5},
  {NULL, 0},
};


// Check mode: the command which was probably meant by an unknown one, or NULL.
static const char * thdatareader_similar_command(const char * word)
{
  if (thcheck_is_keyword(word))
    return NULL;
  const char * cmd = thcheck_similar(word, thtt_commands);
  return (cmd != NULL) ? cmd : thcheck_similar(word, thtt_reader_cmds);
}


// Check mode: kinds of names that are missing if the object is not inserted.
static unsigned thdatareader_get_kinds(thdataobject * objptr)
{
  switch (objptr->get_class_id()) {
    case TT_SURVEY_CMD:
      return THCHECK_SURVEY;
    case TT_SCRAP_CMD:
      return THCHECK_SCRAP;
    case TT_MAP_CMD:
      return THCHECK_MAP;
    case TT_POINT_CMD:
    case TT_LINE_CMD:
    case TT_AREA_CMD:
      return THCHECK_ITEM;
    case TT_DATA_CMD:
      return THCHECK_STATION;
    case TT_IMPORT_CMD:
      return THCHECK_STATION | THCHECK_SURVEY;
    default:
      return 0;
  }
}


// Check mode: whether a wrong line in the body of a command is rather the next
// command and the end of the current one is missing.
static bool thdatareader_is_command(const char * word, int context)
{
  switch (thmatch_token(word, thtt_commands)) {
    case TT_SURVEY_CMD:
    case TT_ENDSURVEY_CMD:
    case TT_SCRAP_CMD:
    case TT_ENDSCRAP_CMD:
    case TT_DATA_CMD:
    case TT_MAP_CMD:
    case TT_SURFACE_CMD:
    case TT_IMPORT_CMD:
    case TT_JOIN_CMD:
      return true;
    case TT_POINT_CMD:
    case TT_LINE_CMD:
    case TT_AREA_CMD:
      return context == THCTX_SCRAP;
    default:
      return (strcmp(word, "equate") == 0) || (strcmp(word, "revise") == 0);
  }
}


bool thdatareader::set_cmd_option(thdataobject * objptr, const thcmd_option_desc & optd, char ** opts, unsigned long opos, bool follow_on)
{
  try {
    objptr->set(optd, opts, this->inp.get_cif_encoding(), opos);
    return true;
  }
  catch (const std::exception& e) {
    if (!thcheck_mode)
      throw;
    objptr->has_error = true;
    if (follow_on)
      thcheck_follow_on();
    thcheck_error(thobjectsrc(this->inp.get_cif_name(), this->inp.get_cif_line_number()), e);
    objptr->recover_set(optd, optd.nargs);
    switch (objptr->get_class_id()) {
      case TT_DATA_CMD:
        break;
      case TT_POINT_CMD:
      case TT_LINE_CMD:
      case TT_AREA_CMD:
        // the first argument is not the name
        if (optd.id == TT_DATAOBJECT_NAME)
          thcheck_names_lost(THCHECK_ITEM);
        break;
      default:
        if ((optd.id == TT_DATAOBJECT_NAME) || (optd.id == 1))
          thcheck_names_lost(thdatareader_get_kinds(objptr));
        break;
    }
    return false;
  }
}


void thdatareader::read(const char * ifname, long lnstart, long lnend, const char * spath, thdatabase * dbptr)
{
  std::unique_ptr<thdataobject> unique_objptr;
  thdataobject * objptr = NULL;  // pointer to the newly created object
  thcmd_option_desc optd;  // option descriptor
  bool inside_cmd = false;
  bool configure_cmd = false;
  bool advanced_end_search = false;
  char * ln, * opt, ** opts;
  const char * endlnopt = NULL;
  int ai, ait, ant;

  // check mode: state after an error
  bool in_head = false;  // reading a command, not its body
  bool is_repeated = false;  // the current line was a wrong line of the previous command
  bool skip_body = false;  // the body of the current command is not read
  bool skip_unknown = false;  // unknown commands are probably a part of the one reported
  bool scrap_lost = false;  // no scrap is open because of an error
  bool type_lost = false;  // which options are allowed is not known
  int body_errors = 0;  // wrong lines one after another

  bool special_lines_only;
  unsigned long lnn;
  special_lines_only = ((lnend >= lnstart) && (lnstart > 0));
  
  this->inp.report_if_missing();
  this->inp.set_file_name(ifname);
  this->inp.cmd_sensitivity_on();
  this->inp.set_search_path(spath);
  this->inp.set_file_suffix(".th:.th2");
  this->inp.sp_scan_on();
  this->inp.reset();
  if ((special_lines_only) && (lnstart > 1))
    this->inp.set_input_sensitivity(false);
  
  thobjectsrc osrc;

  // in check mode reading goes on after an error
  for (bool finished = false; !finished; )
  try {
    while ((ln = this->inp.read_line()) != NULL) {
      const bool after_wrong_line = is_repeated;
      is_repeated = false;

      lnn = this->inp.get_cif_line_number();
      if (this->inp.is_first_file() && (special_lines_only) && (((long)lnn < lnstart) || ((long)lnn > lnend))) {
        if ((long)(lnn + 1) == lnstart)
          this->inp.set_input_sensitivity(true);
        if ((long)lnn > lnend)
          this->inp.set_input_sensitivity(false);
        continue;
      }
    
      // let's test source fname
      osrc.line = this->inp.get_cif_line_number();
      if (strcmp(osrc.name, this->inp.get_cif_name()) != 0)
        osrc.name = dbptr->strstore(this->inp.get_cif_name(), true);
      dbptr->csrc.line = osrc.line;
      dbptr->csrc.name = osrc.name;
    
      // now different behavoiour whether we're inside or outside command
      if (inside_cmd) {
        thsplit_word(&this->bf1, &this->bf2, ln);
             
        // if end_command option, set turn off inside_cmd
        // and insert object into database
        if ((advanced_end_search && objptr->get_cmd_ends_match(this->bf1.c_str())) || 
            (strcmp(this->bf1.c_str(), endlnopt) == 0)) {
          inside_cmd = false;
          //this->inp.cmd_sensitivity_on();
          if (skip_body)
            skip_body = false;
          else if (!configure_cmd)
            dbptr->insert(std::move(unique_objptr));
          else {
            objptr->start_insert();
            configure_cmd = false;
          }
          continue;   
        }
  
        if (skip_body) {
          if (thdatareader_is_command(this->bf1.c_str(), dbptr->ccontext)) {
            // the end of the command is missing, too
            inside_cmd = false;
            skip_body = false;
            skip_unknown = true;
            is_repeated = true;
            this->inp.repeat_line();
          }
          else if ((strncmp(this->bf1.c_str(), "end", 3) == 0) && thcheck_similar(this->bf1, endlnopt))
            this->inp.repeat_line(endlnopt);
          continue;
        }

        // let's parse if an option line
        optd = objptr->get_cmd_option_desc(this->bf1.c_str());
        if (optd.id != TT_DATAOBJECT_UNKNOWN) {
          thsplit_args(&this->mbf1, this->bf2.c_str());
          if (this->mbf1.get_size() < optd.nargs)
            throw thexception(std::format("not enough option arguments -- {} -- must be {}",
              this->bf1.c_str(), optd.nargs));
          optd.nargs = this->mbf1.get_size();
          objptr->set(optd, this->mbf1.get_buffer(), 
            this->inp.get_cif_encoding(),
            thdatareader_get_opos(inside_cmd,configure_cmd));
          body_errors = 0;
          continue;
        }
        
        // if data line (!) set data option      
        optd.id = 0;
        optd.nargs = 1;
        opt = ln;
        while(strcmp(opt,"!") < 0) opt++;
        if (*opt == '!') opt++;
        objptr->set(optd, & opt, this->inp.get_cif_encoding(),
          thdatareader_get_opos(inside_cmd,configure_cmd));
        body_errors = 0;

      }
      else {
        
        
        in_head = true;
        objptr = NULL;

        // first, let's parse arguments
        thsplit_args(&this->mbf1, this->inp.get_value());
        ant = this->mbf1.get_size();
        opts = this->mbf1.get_buffer();
        
        // check if command
        // if no => throw exception        
        if (strcmp(this->inp.get_cmd(),"revise") == 0)
          configure_cmd = true;
        else if (strcmp(this->inp.get_cmd(),"equate") == 0) {
          dbptr->insert_equate(ant, opts);
          in_head = false;
          continue;
        } 
        else {
          if (skip_unknown) {
            // "grade" may be an option of centreline as well
            const int cmd = thmatch_token(this->inp.get_cmd(), thtt_commands);
            if ((cmd == TT_UNKNOWN_CMD) || (cmd == TT_GRADE_CMD)) {
              if (strncmp(this->inp.get_cmd(), "end", 3) == 0)
                skip_unknown = false;
              thcheck_follow_on();
              thcheck_error(osrc, std::format("unknown command -- {}", this->inp.get_cmd()));
              continue;
            }
            // the rest of a body may follow a command placed there by mistake
            skip_unknown = after_wrong_line;
          }
          unique_objptr = dbptr->create(this->inp.get_cmd(), osrc);
          objptr = unique_objptr.get();
          if (objptr == NULL)
            throw thexception(std::format("unknown command -- {}", this->inp.get_cmd()));
          else
            dbptr->check_context(objptr);
            
	        switch(objptr->get_class_id()) {
            case TT_LAYOUT_CMD:
              throw thexception("layout definition not allowed in input files");
              break;
          }
        }

        // analyze the commands options
        type_lost = false;
        bool option_lost = false;  // values of an unknown option may follow

        if (configure_cmd) {
          // let's find an object
          objptr = dbptr->revise(*opts, dbptr->get_current_survey(), osrc);
          if (objptr == NULL)
            throw thexception(std::format("object does not exist -- {}", *opts));
          ai = 1;
          opts++;
        }
        else {
          if (ant < objptr->get_cmd_nargs())
            throw thexception(std::format("not enough command arguments -- must be {}",
              objptr->get_cmd_nargs()));
          optd.nargs = 1;

          // set obligatory arguments
          for (ai = 0; ai < objptr->get_cmd_nargs(); ai++, opts++) {
            optd.id = ai + 1;
            const bool is_set = this->set_cmd_option(objptr, optd, opts,
              thdatareader_get_opos(inside_cmd,configure_cmd));
            type_lost = !is_set && (objptr->get_context() == THCTX_SCRAP);
          }
        }

        ait = ai;
        while (ait < ant) {
          const bool is_option = (**opts == '-');
          // nothing follows an empty argument if it is the last one
          optd = objptr->get_cmd_option_desc(thcheck_mode && (**opts == 0) && (ait + 1 == ant) ? "" : *opts + 1);
          if (configure_cmd && (optd.id == TT_DATAOBJECT_NAME))
            throw thexception("object name configuration not allowed");
          if (optd.id == TT_DATAOBJECT_UNKNOWN) {
            optd.id = ++ai;
            optd.nargs = 1;
            option_lost = option_lost && !is_option;
          }
          else {
            option_lost = false;
            if ((ait + optd.nargs) >= ant)
              throw thexception(std::format("not enough option arguments -- {} -- must be {}", *opts, optd.nargs));
            opts++;
            ait++;
          }
 
          if (!this->set_cmd_option(objptr, optd, opts,
              thdatareader_get_opos(inside_cmd,configure_cmd), type_lost || option_lost))
            option_lost = (optd.id == ai);
          opts += optd.nargs;
          ait += optd.nargs;
        }
           
        in_head = false;
        body_errors = 0;
        if (objptr->get_context() == THCTX_SCRAP || objptr->get_class_id() == TT_SCRAP_CMD)
          scrap_lost = false;

        // if multi line, set that we're inside the command
        // and switch of sensitivity       
        // else insert object into database
        if ((endlnopt = objptr->get_cmd_end()) == NULL)
          if (!configure_cmd)
            dbptr->insert(std::move(unique_objptr));
          else {
            objptr->start_insert();
            configure_cmd = false;
          }
        else {
          if (configure_cmd)
            endlnopt = "endrevise";
          advanced_end_search = objptr->get_cmd_ends_state();
          inside_cmd = true;
          //this->inp.cmd_sensitivity_off();
        }
      }    
    }

    finished = true;

  }
// put everything into try block and throw exception, if error
  catch (const std::exception& e) {
    const thobjectsrc src(this->inp.get_cif_name(), this->inp.get_cif_line_number());
    if (!thcheck_mode)
      throw thexception(src, e);

    if (inside_cmd) {

      // wrong line in the body of a command
      objptr->has_error = true;
      if ((strncmp(this->bf1.c_str(), "end", 3) == 0) && thcheck_similar(this->bf1, endlnopt)) {
        thcheck_error(src, e);
        if (optd.id == 0)
          objptr->recover_set(optd, 0);
        this->inp.repeat_line(endlnopt);
      } else if (thdatareader_is_command(this->bf1.c_str(), dbptr->ccontext)) {
        thcheck_error(src, e);
        // the end of the command is missing, and the line is not a part of it
        if (optd.id == 0)
          objptr->recover_set(optd, 0);
        inside_cmd = false;
        is_repeated = true;
        this->inp.repeat_line();
        skip_unknown = true;
        if (configure_cmd)
          configure_cmd = false;
        else
          dbptr->insert(std::move(unique_objptr));
      } else {
        if ((++body_errors > thcheck_max_body_errors) || (type_lost && (optd.id != 0)))
          thcheck_follow_on();
        thcheck_error(src, e);
        if (optd.id == TT_DATAOBJECT_NAME)
          thcheck_names_lost(thdatareader_get_kinds(objptr));
        thsplit_args(&this->mbf1, optd.id == 0 ? ln : this->bf2.c_str());
        objptr->recover_set(optd, static_cast<int>(this->mbf1.get_size()));
      }

    } else if (!in_head) {

      thcheck_error(src, e);

    } else if (strcmp(this->inp.get_cmd(), "equate") == 0) {

      thcheck_error(src, e);
      dbptr->get_current_survey()->data->recover_set(TT_DATA_EQUATE, ant);

    } else if (configure_cmd) {

      // e.g. revise of an unknown object
      thcheck_error(src, e);
      configure_cmd = false;
      skip_unknown = true;

    } else if (objptr == NULL) {

      // unknown command
      thcheck_error(src, e);
      if (const char * cmd = thdatareader_similar_command(this->inp.get_cmd()); cmd != NULL) {
        this->inp.repeat_line(cmd);
      } else if (strncmp(this->inp.get_cmd(), "end", 3) != 0) {
        const bool in_scrap = (dbptr->ccontext == THCTX_SCRAP);
        thcheck_names_lost(in_scrap ? THCHECK_ITEM : THCHECK_ANY);
        dbptr->check_unknown_cmd = true;
        skip_unknown = true;
        scrap_lost = !in_scrap;
      }

    } else if (((objptr->get_context() & dbptr->ccontext) == 0) && (dbptr->ccontext == THCTX_SCRAP)) {

      // endscrap is missing
      thcheck_error(src, e);
      dbptr->close_scrap();
      scrap_lost = true;
      this->inp.repeat_line();

    } else {

      const bool no_context = (objptr->get_context() & dbptr->ccontext) == 0;
      if (no_context && scrap_lost)
        thcheck_follow_on();
      thcheck_error(src, e);
      thcheck_names_lost(thdatareader_get_kinds(objptr));
      if (no_context)
        scrap_lost = true;
      objptr->has_error = true;
      switch (objptr->get_class_id()) {
        case TT_SURVEY_CMD:
        case TT_SCRAP_CMD:
          // what follows belongs to it
          dbptr->insert(std::move(unique_objptr));
          break;
        default:
          if ((endlnopt = objptr->get_cmd_end()) != NULL) {
            advanced_end_search = objptr->get_cmd_ends_state();
            inside_cmd = true;
            skip_body = true;
          }
          break;
      }
    }
    in_head = false;
  }

  // the end of the last command is missing
  if (inside_cmd)
    thcheck_names_lost(THCHECK_ANY);

  dbptr->end_insert();  

}


thdatareader thdbreader;

