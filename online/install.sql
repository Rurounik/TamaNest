-- Standalone module in the same project as the Vault. No dependency on its tables.
-- The edge worker alone has access. Nothing below takes a device/user identifier.
create schema tn83;
revoke all on schema tn83 from public, anon, authenticated;
grant usage on schema tn83 to service_role;
create unlogged table tn83.room (
  code text primary key check (code ~ '^[0-9]{6}$'),
  mode text not null check (mode in ('D','P')),
  owner uuid not null unique, peer uuid unique, starter uuid,
  frames text[] not null default '{}', done boolean not null default false,
  expires timestamptz not null, check (cardinality(frames)<=4)
);
create unlogged table tn83.quota (
  bucket text primary key, requests integer not null, expires timestamptz not null
);
alter table tn83.room enable row level security;
alter table tn83.quota enable row level security;
revoke all on all tables in schema tn83 from public, anon, authenticated;
grant select, insert, update, delete on all tables in schema tn83 to service_role;

-- Connection UUID is assigned in the function worker, never read from a socket.
-- One row lock serializes two joins, two B presses and any competing final ACK.
create function public.tn83_wire(op text, sid uuid, val text, gate text)
returns jsonb language plpgsql security invoker set search_path = ''
as $$
declare
  r tn83.room%rowtype;
  n integer; md text; pin text; tick timestamptz := clock_timestamp();
begin
  if sid is null then return '{"err":"E"}'; end if;
  if op in ('H','J') then
    if gate is null or length(gate)<>32 then return '{"err":"E"}'; end if;
    delete from tn83.quota where expires<=tick;
    delete from tn83.room where expires<=tick;
    insert into tn83.quota as q values (gate,1,tick+interval '60 seconds')
      on conflict (bucket) do update set requests=q.requests+1 returning requests into n;
    if n>18 then return '{"err":"L"}'; end if;
    if val is null or val !~ '^[DP][0-9]{6}$' then return '{"err":"E"}'; end if;
    md:=left(val,1); pin:=substr(val,2);
    if op='H' then
      if (select count(*) from tn83.room)>=128 then return '{"err":"L"}'; end if;
      insert into tn83.room(code,mode,owner,expires)
        values(pin,md,sid,tick+interval '94 seconds')
        on conflict do nothing returning * into r;
      if not found then return '{"err":"T"}'; end if;
    else
      update tn83.room set peer=sid, expires=tick+interval '36 seconds'
       where code=pin and mode=md and peer is null and owner<>sid and expires>tick
       returning * into r;
      if not found then return '{"err":"N"}'; end if;
    end if;
  else
    select * into r from tn83.room where (owner=sid or peer=sid) and expires>tick for update;
    if not found then return '{"err":"X"}'; end if;
    if op='X' then
      -- Preserve the final ACK for the peer still waiting for it.
      if not r.done then delete from tn83.room where code=r.code; end if;
      return '{"err":"X"}';
    elsif op='B' and r.peer is not null then
      if r.starter is null then
        update tn83.room set starter=sid, expires=tick+interval '20 seconds'
         where code=r.code returning * into r;
      end if;
    elsif op='F' and r.starter is not null then
      n:=cardinality(r.frames);
      if n>=4 or ((r.starter=sid)<>(n%2=0)) or val is null or val !~ '^[0-9a-f]{32}$'
          or left(val,8)<>(case r.mode when 'D' then '4447434c' else '44477044' end)
          or substr(val,9,4)<>(lpad(to_hex(n+case r.mode when 'D' then 0 else 16 end),2,'0')||'00')
      then return '{"err":"E"}'; end if;
      update tn83.room set frames=array_append(frames,val)
       where code=r.code returning * into r;
    elsif op='A' and cardinality(r.frames)=4 and r.starter=sid then
      update tn83.room set done=true,expires=tick+interval '12 seconds'
       where code=r.code returning * into r;
    elsif op<>'?' then return '{"err":"E"}';
    end if;
  end if;
  return jsonb_build_object('paired',r.peer is not null,'first',r.starter=sid,
                             'frames',r.frames,'done',r.done);
end $$;
revoke all on function public.tn83_wire(text,uuid,text,text) from public, anon, authenticated;
grant execute on function public.tn83_wire(text,uuid,text,text) to service_role;
