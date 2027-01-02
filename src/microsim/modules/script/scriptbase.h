/***************************************************************************
 *   Copyright (C) 2022 by Santiago González                               *
 *                                                                         *
 *   License: AGPL-3.0                                                     *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#pragma once

#include <QPair>
#include <QSet>

#include "angelscript.h"
#include "as_jit.h"

#include "e-element.h"

class asDebugger;
class asCJITCompiler;

class ScriptBase : public eElement
{
    public:
        ScriptBase( QString name );
        ~ScriptBase();

        void MessageCallback( const asSMessageInfo* msg );

        virtual int compileScript();

        virtual void setScriptFile( QString scriptFile, bool compile=true );
        virtual void setScript( QString script );

        asIScriptEngine*  engine()  { return m_aEngine; }
        asIScriptContext* context() { return m_context; }

        void callFunction( asIScriptFunction* func );
        int callFunction0( asIScriptFunction* func, asIScriptContext* context );
        inline void prepare( asIScriptFunction* func ) { m_context->Prepare( func ); }
        void execute();
        int getExeStatus() { return m_status; }

        void setDebugger( asDebugger* d ) { m_debugger = d; }

    protected:
        void printError( asIScriptContext* context );
        void clearErrors() { m_scriptErrors.clear(); } // Errors will be shown again
        int compileSection( QString sriptFile, QString text );

        int m_status;

        QString m_script;
        QString m_scriptFile;
        QString m_scriptFolder;

        asCJITCompiler* m_jit;
        asIScriptEngine* m_aEngine;
        asIScriptModule* m_asModule;
        asIScriptContext* m_context;

        asDebugger* m_debugger;

        QSet<QPair<int,int>> m_scriptErrors; // Errors already shown: function Id, line
};
