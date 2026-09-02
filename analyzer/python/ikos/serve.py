###############################################################################
#
# REST API over an ikos output database, based on FastAPI.
#
# FastAPI and uvicorn are optional dependencies: install them with
# `pip install ikos[serve]`.
#
# Author: Alternative Intelligence (NIKOS)
#
# Contact: https://github.com/alternative-intelligence-cp/nikos
#
###############################################################################
import argparse
import contextlib
import json
import os
import sys

from ikos import output_db
from ikos.enums import CheckKind, CheckerName, ChecksTable, Result

try:
    import uvicorn
    from fastapi import FastAPI, HTTPException
except ImportError:  # pragma: no cover
    uvicorn = None
    FastAPI = None
    HTTPException = None


def _require_dependencies():
    if FastAPI is None or uvicorn is None:
        sys.stderr.write('error: ikos-serve requires fastapi and uvicorn, '
                         'install them with: pip install ikos[serve]\n')
        sys.exit(1)


def create_app(db_path):
    ''' Create the FastAPI application serving the given database '''
    _require_dependencies()

    if not os.path.isfile(db_path):
        raise FileNotFoundError('no such database: %s' % db_path)

    @contextlib.asynccontextmanager
    async def lifespan(app):
        app.state.db = output_db.OutputDatabase(db_path)
        try:
            yield
        finally:
            app.state.db.close()

    app = FastAPI(title='NIKOS reporting API',
                  description='REST API over an ikos output database',
                  lifespan=lifespan)

    def db():
        return app.state.db

    @app.get('/api/info')
    def get_info():
        ''' Return the analysis settings '''
        return {'settings': db().load_settings()}

    @app.get('/api/metrics')
    def get_metrics():
        ''' Return the analysis timing results '''
        return {'metrics': [{'pass': name, 'time': time}
                            for name, time in db().load_timing_results()]}

    @app.get('/api/files/{file_id}')
    def get_file(file_id: int):
        ''' Return the path of a file '''
        for f in db().files:
            if f.id == file_id:
                return {'id': f.id, 'path': f.path}
        raise HTTPException(status_code=404, detail='File not found')

    def check_to_dict(row):
        info = {}
        if row[ChecksTable.INFO]:
            try:
                info = json.loads(row[ChecksTable.INFO])
            except ValueError:
                pass
        return {
            'id': row[ChecksTable.ID],
            'kind': CheckKind.short_name(row[ChecksTable.KIND]),
            'checker': CheckerName.short_name(row[ChecksTable.CHECKER]),
            'status': Result.str(row[ChecksTable.STATUS]),
            'statement_id': row[ChecksTable.STATEMENT_ID],
            'operands': row[ChecksTable.OPERANDS],
            'call_context_id': row[ChecksTable.CALL_CONTEXT_ID],
            'info': info,
        }

    @app.get('/api/checks')
    def get_checks(status: str = None, kind: str = None):
        ''' Return the checks, optionally filtered by status and kind '''
        query = 'SELECT * FROM checks WHERE 1=1'
        params = []
        if status:
            try:
                params.append(Result.from_str(status.lower()))
            except KeyError:
                raise HTTPException(status_code=400,
                                    detail='Invalid status: %s' % status)
            query += ' AND status = ?'
        if kind:
            try:
                params.append(CheckKind.from_short_name(kind))
            except KeyError:
                raise HTTPException(status_code=400,
                                    detail='Invalid check kind: %s' % kind)
            query += ' AND kind = ?'
        cursor = db().con.cursor()
        cursor.execute(query, params)
        return {'checks': [check_to_dict(row) for row in cursor]}

    @app.get('/api/checks/{check_id}')
    def get_check(check_id: int):
        ''' Return a check with the location of its statement '''
        cursor = db().con.cursor()
        cursor.execute('SELECT * FROM checks WHERE id = ?', (check_id,))
        row = cursor.fetchone()
        if row is None:
            raise HTTPException(status_code=404, detail='Check not found')
        check = check_to_dict(row)
        cursor.execute('SELECT file_id, line, column FROM statements WHERE id = ?',
                       (check['statement_id'],))
        statement = cursor.fetchone()
        if statement is not None:
            file_id, line, column = statement
            path = None
            if file_id is not None:
                cursor.execute('SELECT path FROM files WHERE id = ?', (file_id,))
                file_row = cursor.fetchone()
                path = file_row[0] if file_row else None
            check['location'] = {'file': path, 'line': line, 'column': column}
        return check

    return app


def parse_arguments(argv):
    parser = argparse.ArgumentParser(
        description='Serve an ikos output database through a REST API')
    parser.add_argument('file', help='ikos output database (.db)')
    parser.add_argument('--host', default='127.0.0.1', help='Listening address')
    parser.add_argument('--port', default=8000, type=int, help='Listening port')
    return parser.parse_args(argv)


def main(argv=None):
    if argv is None:
        argv = sys.argv[1:]
    opt = parse_arguments(argv)
    _require_dependencies()
    if not os.path.isfile(opt.file):
        sys.exit('ikos-serve: error: no such database: %s' % opt.file)
    uvicorn.run(create_app(opt.file), host=opt.host, port=opt.port)


if __name__ == '__main__':
    main()
